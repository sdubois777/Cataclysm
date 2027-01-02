// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNamedTag.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmSecondSelf.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "Misc/ScopeExit.h"
// For the owner's ailment rule, asked of a trap's damage over time. Traps layer 4, 2026-10-21 (a tenth of maximum
// health until the ruling of 2026-11-26, more than nought dealt since).
#include "AbilitySystem/CataclysmAilments.h"
// For what a blow resolved to, so a burn is refused on an evaded one.
// Issue #1156.
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmDetonation.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmDeployableSelfBlast.h"
// For the chaos pool a killed minion leaves its commander. Ruled 2026-10-06.
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStruckOnce.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmTeams.h"
// For the copy of its summoner's last skill a gadget casts. Ruled 2026-10-14.
#include "AbilitySystem/CataclysmTriggeredSkill.h"
// For the Saboteur's Fervour on placing, triggering and hitting with its devices, and the gadget-placed event.
// Slice C of plan_death_and_war.md, 2026-11-24.
#include "AbilitySystem/CataclysmWarFervour.h"
// For a skill gadget's clock, its skill and which skills it may cast. Ruled 2026-10-16.
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
// For the Fervour Overcharge and Overclock take from the summoner. The War trees' window 2, 2026-11-28.
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
// For the basic attack gadget's clock, the player's swing interval. Ruled 2026-10-16, stack 2.
#include "AbilitySystem/CataclysmBasicAttack.h"
// For a Warhound's blow, its taunt and where it appears. Warlord's Will's six-piece, ruled 2026-10-17 and 2026-10-18.
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTaunt.h"
// For the allowance a beat may come early by, which a minion's own taunt shares. Issue #2885, C3.
#include "AbilitySystem/CataclysmTauntAura.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmHitLog.h"
#include "AIController.h"
// For the level a minion's own health and damage are raised by, and for the
// fallback when the summoner has no player state. Issue #340.
#include "Character/CataclysmPlayerClassStats.h"
#include "GameFramework/Pawn.h"
#include "Player/CataclysmPlayerState.h"
// The level of a slot's skill, which lowers its skill gadget's and skill trap's reserve. Issue #2802.
#include "Character/CataclysmSkillLevels.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPowerScore.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmCombatSummary.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
// The floor under a gadget, which it is stood on at its placing and as it walks (2026-12-03).
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Data/CataclysmHeldTable.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
// For a skill trap's tint, dim while arming and lit when armed. Ruled 2026-10-19 (T12).
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Half-height and radius of the imp's collision capsule, in centimetres. */
	constexpr float MinionCapsuleRadius = 30.0f;
	constexpr float MinionCapsuleHalfHeight = 45.0f;

	/**
	 * How a minion's blow arrives, for either of the two ways it deals damage.
	 *
	 * A MINION NEVER CRITICALLY STRIKES, and saying so at the call site is the
	 * only way to get that right. Its damage is dealt in its summoner's name --
	 * the two ApplyHit calls below pass `Summoner` as the attacker -- so the
	 * character whose critical strike chance the engine reads is the player.
	 * The design forbids the inheritance: "A minion does not take the summoner's
	 * weapon damage, flat added damage, attack speed, critical strike chance or
	 * multiplier, penetration" (docs/Cataclysm_GDD_v2.md:1747), and minion damage
	 * was fitted at the top of its band precisely because a minion "has no
	 * critical strike layer to compound with" (:1776).
	 *
	 * AND IT PENETRATES NOTHING, which is the other half of that same sentence.
	 * Both penetration stats are read off the attacker in the same place the
	 * critical strike chance is, and a piercing weapon adds a third share of
	 * armour ignored on top, so an imp was cutting into a target's armour and
	 * resistance by whatever its summoner's gear supplied. Issue #659. A minion
	 * has nothing of its own to put in its place -- no type in
	 * `game/Data/MinionTypes.csv` states penetration and a minion carries no
	 * combat attribute set -- so it penetrates zero.
	 *
	 * AND IT CARRIES NO WEAPON SUB-TYPE, which is the third thing that crossed by
	 * the same route. The weapon a hit is credited to is read off the effect
	 * causer, which is this summoner, so a sword made an imp deal 10% more to
	 * health and a wand made it strip 10% more energy shield. No sentence of the
	 * design names sub-types; the general rule blocks them, because a minion
	 * reaches its summoner through exactly three channels and this is not one of
	 * them. Issue #676.
	 */
	/**
	 * The level a minion's own base health and damage are raised by.
	 *
	 * THE SUMMONER'S, NOT THE MINION'S. A minion has no level of its own; the
	 * design's phrase is "the type's own base, raised by the summoner's
	 * level".
	 *
	 * THE FALLBACK IS NOT A CORNER CASE. A character's level lives on its
	 * player state, and an ENEMY summoner has none -- which is what the two
	 * branches below the player's answer.
	 * `UCataclysmEquipmentComponent` asks the same question the same way.
	 *
	 * AN ENEMY SUMMONER IS AT ITS TIER'S REFERENCE LEVEL. Issue #1702, ruled
	 * 2026-10-29, a judgement following a precedent: the design raises a
	 * minion by "the summoner's level" and an enemy has none, so it takes the
	 * level `UCataclysmPowerScore::ReferenceCharacter` gives the difficulty
	 * tier, which is how the Corrupted Stalker takes its own. No shipped path
	 * reaches this today: risen imps need their curser or killer to hold a
	 * stat only a player's stat line carries.
	 *
	 * A MINION SUMMONER IS AT ITS OWN SUMMONER'S LEVEL, asked the same way.
	 *
	 * AND ANYTHING ELSE FALLS BACK TO A PREVIEW CONTROL, which only test
	 * scaffolding reaches today: a bare actor standing in for a summoner.
	 * `UCataclysmPlayerClassStats::ChosenLevel` is documented as "which level
	 * the console variable asks for", meant for previewing class stats in the
	 * editor rather than describing anything in the world. Kept, ruled the
	 * same day, because every minion figure those tests assert is at it.
	 */
	int32 LevelOfSummoner(const AActor* Summoner, int32 Depth = 0)
	{
		if (const APawn* Pawn = Cast<const APawn>(Summoner))
		{
			if (const ACataclysmPlayerState* State =
					Pawn->GetPlayerState<ACataclysmPlayerState>())
			{
				return State->GetCharacterLevel();
			}
		}
		if (const ACataclysmMinion* Minion = Cast<const ACataclysmMinion>(Summoner))
		{
			// A CHAIN OF MINIONS IS FOLLOWED, NOT LOOPED: a summoner that names
			// itself, or a ring, stops at the preview level below.
			if (Depth < 8 && Minion->Summoner != Summoner)
			{
				return LevelOfSummoner(Minion->Summoner, Depth + 1);
			}
		}
		else if (Summoner && Summoner->IsA<ACataclysmEnemyCharacter>())
		{
			return UCataclysmPowerScore::ReferenceCharacter(
				ACataclysmGameMode::DifficultyTierIn(Summoner)).Level;
		}
		return UCataclysmPlayerClassStats::ChosenLevel();
	}

	/**
	 * A base figure raised by a level, which is how the minion type table is
	 * read.
	 *
	 * `Base + PerLevel * Level`, AND THE ARITHMETIC IS NOT A CHOICE. The other
	 * reading, `Base + PerLevel * (Level - 1)`, is what the simulation's
	 * character model uses for a PLAYER -- and the minion table's numbers were
	 * authored against this one. `tools/tests/test_minion_stat_blocks.py`
	 * asserts three imps out-damage their summoner's basic attack at every
	 * difficulty tier; at tier 1 that is 410 a second against the summoner's
	 * 382 under this arithmetic and 378 under the other, so the other fails.
	 * Every tier from 2 upward holds either way, which is why it had to be
	 * measured rather than argued.
	 *
	 * THE TWO CONVENTIONS DIFFER BY ONE LEVEL'S WORTH AND NOTHING SAYS THEY
	 * ARE MEANT TO. Issue #1700 carries it, rather than quietly aligning them,
	 * because changing either is a balance change nobody asked for. Everything
	 * about a minion uses this form -- `tools/tests/test_minion_stat_blocks.py`
	 * lines 49 and 54 have since before this code was written -- and everything
	 * about a player uses the other, in `CataclysmClassStats.cpp`,
	 * `CataclysmSkillSlots.cpp` and `sim/cataclysm_sim/character.py`.
	 */
	float RaisedByLevel(float Base, float PerLevel, int32 Level)
	{
		return Base + PerLevel * static_cast<float>(Level);
	}

	/**
	 * What one of the summoner's stats stands at, or nothing.
	 *
	 * THE SIBLING OF `UCataclysmCommand::SummonerMultiplierFor`, which lived
	 * above this until issue #1715 moved it, and it reads a flag rather
	 * than a multiplier: `minion_explodes_on_death` is a stat a passive row
	 * sets to one, so what matters is whether it is above zero. Issue #1515.
	 *
	 * `StatForSkill` RATHER THAN THE ATTRIBUTE, because the stat has no
	 * gameplay attribute at all -- it is one of the names in
	 * `UCataclysmPlayerClassStats::StatsWithNoAttribute` -- so the recorded
	 * stat line is the only place its value exists. Nothing for a summoner
	 * with no stat line, which is ordinary: an enemy summoner never has one.
	 */
	float SummonerStat(const AActor* Summoner, const TCHAR* Stat)
	{
		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Summoner));
		return Theirs
			? Theirs->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f)
			: 0.0f;
	}

	// ANY ACTOR RATHER THAN A MINION, SINCE SHARED RUIN. Issue #1515. A thrall
	// is a taken enemy character, and its death blast is dealt by the thrall.
	FCataclysmHitDelivery MinionDelivery(AActor* Minion, bool bIsArea)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bIsArea = bIsArea;

		// AND THE MINION IS NAMED AS WHAT DEALT IT. Issue #41, slice 4. It goes
		// on the effect as the source object, which the hit and death notices
		// read to say a minion struck and which none of the rules that work out
		// damage reads, so every exclusion below works exactly as it did.
		//
		// AND SINCE ISSUE #1515 IT DECIDES WHOSE THE BLOW IS. The notice's
		// attacker used to be the instigator for every blow, which made a
		// minion's hit and kill the summoner's; `UCataclysmCombatEvents::
		// NoteBlow` now reads this field, asks
		// `ACataclysmMinion::HitsCountAsTheSummoners`, and credits the summoner
		// only when it holds the Conduit keystone.
		Delivery.DealtBy = Minion;

		// THESE THREE ARE NO LONGER THE ONLY THING STOPPING A SUMMONER'S NUMBERS.
		// Issue #1515. Until 2026-09-17 a minion struck in its summoner's name,
		// so a critical strike chance, a penetration figure and a weapon
		// sub-type were all read off the summoner unless a flag said otherwise,
		// and a reading added later crossed to every minion in the game until
		// somebody remembered to add a flag for it. The minion is its own
		// instigator now: it carries no combat attribute set and no weapon, so
		// those readings find nothing of its own. The flags are kept because
		// they state the rule rather than leaving it to what a minion happens
		// not to have, and because issue #340 may one day give a minion figures
		// of its own -- at which point "a minion never critically strikes" has
		// to go on being true.
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotPenetrate = true;
		Delivery.bCarriesNoWeaponSubType = true;

		// AND NO LEECH, WHICH IS NOW A DIFFERENT QUESTION FROM THE THREE ABOVE.
		// Leech is read off the attacker's VITAL attribute set, and a minion has
		// one -- its leech figures exist and are zero -- so "a minion does not
		// take its summoner's leech" is true of its own accord since the
		// instigator changed. What this flag now forbids is a minion leeching
		// from figures of ITS OWN, which the design does not ask for and no data
		// can produce today. It is kept so that this change moves no behaviour,
		// and the decision to keep it is recorded rather than assumed. Issue
		// #895.
		//
		// A MINION DOES LEECH SINCE MINION GEAR STEP 2 (2026-12-19), AND NOT THROUGH ITS OWN FIGURES: its commander's
		// `minion_life_leech` rows pay it in `UCataclysmLeech::NoteMinionHit`, which runs outside this flag's check as
		// Shared Leech does. The flag still keeps the minion's own, always nought, figures out.
		Delivery.bCannotLeech = true;

		// THE RETALIATION EXCLUSION IS GONE, AND THAT IS A DECISION RATHER THAN
		// AN OVERSIGHT. The project owner decided on 2026-09-18 that a minion
		// takes the retaliation its own blow provokes, as the thing that swung
		// would in any other case. The exclusion existed to stop a summoner
		// standing well away from the fight taking damage for its minion's blow,
		// and that reason went with the instigator: retaliation is paid back to
		// whoever dealt the blow, and a minion now deals its own. Minion builds
		// lose minions to reflecting enemies, which the owner accepted.
		// `Cataclysm.Retaliation.AMinionTakesTheRetaliationItsOwnBlowProvokes`
		// is the case that holds it.

		// AND IT CARRIES NO CHANCE TO APPLY AN AILMENT. The chances are worked
		// out from the attacker when the blow is built, so this stopped a
		// summoner's chance to bleed from gear reaching every imp. The design
		// names "chance to apply an ailment" among what does not cross, and the
		// flag says so rather than resting on a minion having no such chances of
		// its own. Issue #899. UNDER CONDUIT THE SUMMONER'S CHANCES STILL DO NOT
		// TRAVEL ON THE BLOW: they are added to the minion's own roll where it
		// lands (`UCataclysmAilments::RollForAFollowersBlow`, ruled 2026-12-20).
		Delivery.bCarriesNoAilmentChance = true;

		// AND IT REPORTS NO DISTANCE TO ITS TARGET, the seventh. Issue #1596.
		//
		// THIS ONE IS NOT LIKE THE SIX ABOVE AND THE DIFFERENCE IS WORTH SAYING.
		// Each of those stops a CAPABILITY of the summoner's from crossing -- its
		// critical strike, its penetration, its weapon, its leech, its ailment
		// chances -- and in each case the number that would have crossed was
		// simply the wrong number. Here the number is defensible: a distance
		// measured on this blow is the summoner's distance to the minion's
		// target, and "enemies within 5 meters of you" is a question about where
		// the WEARER stands, so that is arguably what the sentence asks for.
		//
		// IT IS REFUSED ON A DIFFERENT GROUND: a player's conditional damage
		// bonus should not reach a minion's blow at all. Path of Exile treats a
		// minion's actions as separate from its summoner's, and Last Epoch's own
		// documentation says a character's modifiers do not apply unless minions
		// are specified. `docs/DECISIONS.md` carries the sources and the ruling.
		//
		// AND IT IS SAID HERE RATHER THAN LEFT TO HAPPEN BY ITSELF. A row scoped
		// to a skill tag already cannot match this blow, because the two ApplyHit
		// calls below pass an empty tag container -- but that is a coincidence
		// rather than a safeguard, and it would vanish the moment a minion's blow
		// carried its skill's tags.
		Delivery.bCarriesNoTargetDistance = true;

		// AND IT REPORTS NO STATE OF ITS TARGET EITHER, the eighth. Issue #45.
		//
		// THE SAME GROUND AS THE SEVENTH AND A WEAKER CASE FOR MEASURING IT. The
		// distance above at least reports the wrong end of the blow; whether this
		// minion's target is staggered is a fact about that target and is exactly
		// the same whoever struck it, so there is no wrong number here to point
		// at. It is refused purely because a player's conditional damage bonus
		// should not reach a minion's blow -- which is the real reason the
		// seventh is refused as well, stated there in full.
		//
		// SET TOGETHER WITH THE SEVENTH AND ALWAYS WILL BE. If a third reading of
		// the target appears, the three should become one flag.
		Delivery.bCarriesNoTargetState = true;
		return Delivery;
	}

	/** How fast it walks, in centimetres per second, when its type states
	 *  nothing. Faster than a monster, because Summon Imp is written as "fast
	 *  swarming melee". A type that states a move speed overrides it. */
	constexpr float MinionWalkSpeedCmPerSecond = 500.0f;

	/** Where the imported minion type table lives. */
	const TCHAR* MinionTypeTablePath = TEXT("/Game/Data/DT_MinionTypes.DT_MinionTypes");
}

const UDataTable* ACataclysmMinion::LoadTypeTable()
{
	const UDataTable* Table = CataclysmHeldTable::Load(MinionTypeTablePath);
	if (!Table)
	{
		// Loudly, and naming both scripts, because the two failures look the
		// same from here: the workbook never produced the CSV, or the CSV was
		// never imported as an asset.
		UE_LOG(LogCataclysm, Error,
			TEXT("Could not load %s. It is produced by "
				 "tools/generate_datatable_assets.py from game/Data/"
				 "MinionTypes.csv, which tools/generate_datatables.py produces "
				 "from the Minion Types sheet of "
				 "docs/All_Things_Cataclysm.xlsx."), MinionTypeTablePath);
	}
	return Table;
}

const FCataclysmMinionTypeRow* ACataclysmMinion::FindType(
	const UDataTable* Table, const FString& InTypeName)
{
	if (!Table || InTypeName.IsEmpty())
	{
		return nullptr;
	}

	// MATCHED ON THE ROW NAME, which is what the Minions parameter writes:
	// `Ballista:2` names the Ballista row. The generator's
	// validate_minion_references already refuses a name the sheet does not
	// have, so a miss here means the table is stale rather than the cell wrong.
	const FCataclysmMinionTypeRow* Found = nullptr;
	Table->ForeachRow<FCataclysmMinionTypeRow>(
		TEXT("ACataclysmMinion::FindType"),
		[&](const FName& RowName, const FCataclysmMinionTypeRow& Row)
		{
			if (!Found && RowName.ToString().Equals(InTypeName, ESearchCase::IgnoreCase))
			{
				Found = &Row;
			}
		});

	return Found;
}

int32 ACataclysmMinion::LevelOfSummonerFor(const AActor* Summoner)
{
	return LevelOfSummoner(Summoner);
}

void ACataclysmMinion::TypeFiguresAtLevel(const FCataclysmMinionTypeRow& Type, int32 Level, float& OutHealth,
										  float& OutDamagePerHit)
{
	// THE SAME ARITHMETIC `Spawn` RAISES A MINION BY, so a thrall measured against an Imp is measured against the Imp
	// `Spawn` makes. See `RaisedByLevel` for why it is `Base + PerLevel x Level`.
	OutHealth = RaisedByLevel(Type.BaseHealth, Type.HealthPerLevel, Level);
	OutDamagePerHit = RaisedByLevel(Type.BaseDamage, Type.DamagePerLevel, Level);
}

namespace
{
	/** A type row's comma-separated Tags column as tags, leaving out any name that is not a registered tag. */
	FGameplayTagContainer MinionTypeRowTags(const FCataclysmMinionTypeRow& Type)
	{
		FGameplayTagContainer Tags;
		TArray<FString> Named;
		Type.Tags.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
		for (FString& Each : Named)
		{
			Each.TrimStartAndEndInline();
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(
				FName(*Each), /*ErrorIfNotFound=*/false);
			if (Tag.IsValid())
			{
				Tags.AddTag(Tag);
			}
		}
		return Tags;
	}
}

FGameplayTagContainer ACataclysmMinion::TagsOfType(const FString& InTypeName)
{
	const FCataclysmMinionTypeRow* Type = FindType(LoadTypeTable(), InTypeName);
	return Type ? MinionTypeRowTags(*Type) : FGameplayTagContainer();
}

FCataclysmHitDelivery ACataclysmMinion::OwnBlowDelivery(AActor* Follower)
{
	return MinionDelivery(Follower, /*bIsArea=*/false);
}

bool ACataclysmMinion::HitsCountAsTheSummoners(const ACataclysmMinion* Minion)
{
	// THE TOP OF ITS CHAIN OF COMMAND IS ASKED, NOT THE MINION, because the
	// keystone is the commander's and a minion carries no passive tree of its
	// own; `UCataclysmCommand::CommanderCountedFor` asks it for every follower,
	// thralls included. The header says what Conduit brings across.
	return IsValid(Minion) && UCataclysmCommand::BlowsCountAsTheCommanders(Minion);
}

ACataclysmMinion::ACataclysmMinion()
{
	// ONE THING TO DO PER FRAME, AND ONLY FOR A MINION THAT WALKS: keep its walking speed at 1.25 times its
	// summoner's, which changes whenever the summoner's does. Issue #2793. Its controller still thinks on a timer and
	// the character movement component still walks it. Off until `Spawn` says whether it walks, so a turret, a
	// ballista and a trap never tick.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;

	// The same brain a monster has. What differs is its side and what its
	// attacks are worth, not how it decides.
	AIControllerClass = ACataclysmEnemyController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	AbilitySystemComponent = CreateDefaultSubobject<UCataclysmAbilitySystemComponent>(
		TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);

	VitalAttributes = CreateDefaultSubobject<UCataclysmVitalAttributeSet>(
		TEXT("VitalAttributes"));

	// SMALLER THAN AN ENEMY AND SMALLER THAN THE PLAYER, so that three of them
	// around a fight are recognisable as imps rather than as more monsters.
	GetCapsuleComponent()->InitCapsuleSize(MinionCapsuleRadius, MinionCapsuleHalfHeight);

	GetCharacterMovement()->MaxWalkSpeed = MinionWalkSpeedCmPerSecond;
	UncommandedWalkSpeedCmPerSecond = MinionWalkSpeedCmPerSecond;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 640.0f, 0.0f);

	// A stand-in body, for the same reason the player and every enemy have one:
	// this project's Content folder holds no meshes at all, so without it an imp
	// is an invisible capsule and there is no way to tell whether one is there.
	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(RootComponent);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetRelativeScale3D(FVector(
		(MinionCapsuleRadius * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		(MinionCapsuleRadius * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		(MinionCapsuleHalfHeight * 2.0f) / ACataclysmCharacterBase::BasicShapeSize));

	// A cone rather than the cylinder the player and enemies use, so an imp is
	// distinguishable from both at a glance. Engine content, found by path, so
	// this adds no asset to the project. A failure here is not fatal: the
	// capsule is still there and still takes damage, it is just invisible.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(
		TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (ConeMesh.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(ConeMesh.Object);
	}
}

UAbilitySystemComponent* ACataclysmMinion::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ACataclysmMinion::BeginPlay()
{
	Super::BeginPlay();

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
}

namespace
{
	FGameplayTag DeployableTag()
	{
		static const FCataclysmNamedTag Named(TEXT("Type.Deployable"));
		return Named.Get();
	}

	/** The tag that makes a machine a trap. Ruled 2026-10-07. See `IsTrap`. */
	FGameplayTag TagOfATrap()
	{
		static const FCataclysmNamedTag Named(TEXT("Type.Trap"));
		return Named.Get();
	}

	/**
	 * The tag every machine that is not a trap carries, so a row meaning gadgets alone can say so. The coordinating
	 * session's ruling of 2026-11-25, for the Saboteur's "your gadgets" rows: carried by the type rows (BoltTurret,
	 * Ballista, SkillGadget), which `tools/generate_datatables.py` holds to `IsGadget`.
	 */
	FGameplayTag TagOfAGadget()
	{
		static const FCataclysmNamedTag Named(TEXT("Type.Gadget"));
		return Named.Get();
	}

	/** The tags a machine's own blow reads its summoner's rows by: `Type.Deployable`, and `Type.Gadget` since 2026-11-25. */
	FGameplayTagContainer TagsNamingMachines()
	{
		FGameplayTagContainer Named;
		for (const FGameplayTag& Each : {DeployableTag(), TagOfAGadget()})
		{
			if (Each.IsValid())
			{
				Named.AddTag(Each);
			}
		}
		return Named;
	}
}

bool ACataclysmMinion::IsDeployable() const
{
	const FGameplayTag Deployable = DeployableTag();
	return Deployable.IsValid() && TypeTags.HasTagExact(Deployable);
}

bool ACataclysmMinion::IsTrap() const
{
	const FGameplayTag Trap = TagOfATrap();
	return IsDeployable() && Trap.IsValid() && TypeTags.HasTagExact(Trap);
}

bool ACataclysmMinion::IsGadget() const
{
	return IsDeployable() && !IsTrap();
}

const TCHAR* ACataclysmMinion::GadgetsTargetMostHealthStat = TEXT("gadgets_target_most_health");

const TCHAR* ACataclysmMinion::GadgetExtraReserveStat = TEXT("gadget_extra_reserve");
const TCHAR* ACataclysmMinion::GadgetEmpowerCostLessStat = TEXT("gadget_empower_cost_less");
const TCHAR* ACataclysmMinion::GadgetEmpowerFreeEverySecondsStat = TEXT("gadget_empower_free_every_seconds");
const TCHAR* ACataclysmMinion::GadgetSurvivesLethalOnceStat = TEXT("gadget_survives_lethal_once");
const TCHAR* ACataclysmMinion::GadgetRegenPercentAboveHalfStat = TEXT("gadget_regen_percent_above_half");
const TCHAR* ACataclysmMinion::GadgetIgnoreHitChanceStat = TEXT("gadget_ignore_hit_chance");
const TCHAR* ACataclysmMinion::CoordinatedStrikeAllGadgetsStat = TEXT("coordinated_strike_all_gadgets");
const TCHAR* ACataclysmMinion::GadgetPowerSurgeStat = TEXT("gadget_power_surge");
const TCHAR* ACataclysmMinion::GadgetsEvadeWithYourEvasionStat = TEXT("gadgets_evade_with_your_evasion");
const TCHAR* ACataclysmMinion::StrikeWithGadgetsPercentStat = TEXT("strike_with_gadgets_percent");
const TCHAR* ACataclysmMinion::GadgetShotsPassThroughWallsStat = TEXT("gadget_shots_pass_through_walls");
const TCHAR* ACataclysmMinion::TrapCopyOnPlaceChanceStat = TEXT("trap_copy_on_place_chance");
const TCHAR* ACataclysmMinion::TrapReuseFervourCostStat = TEXT("trap_reuse_fervour_cost");
const TCHAR* ACataclysmMinion::TrapReuseFervourCostLessStat = TEXT("trap_reuse_fervour_cost_less");
const TCHAR* ACataclysmMinion::TrapReuseMorePercentStat = TEXT("trap_reuse_more_percent");
const TCHAR* ACataclysmMinion::TrapReplacesOldestMorePercentStat = TEXT("trap_replaces_oldest_more_percent");
const TCHAR* ACataclysmMinion::TrapMostActiveStat = TEXT("trap_most_active");
const TCHAR* ACataclysmMinion::TrapFirstTriggerStunSecondsStat = TEXT("trap_first_trigger_stun_seconds");
const TCHAR* ACataclysmMinion::TrapUnreservedDrainPerSecondStat = TEXT("trap_unreserved_drain_per_second");

static TAutoConsoleVariable<float> CVarScattershotRoll(
	TEXT("Cataclysm.ScattershotRoll"),
	-1.0f,
	TEXT("Pins Scattershot's roll, 0-100. -1 rolls normally. 0 places a second trap whenever there is any chance to."),
	ECVF_Default);

namespace CataclysmWarTreesW2
{
	/** A player's trap figure, never below nought. */
	float TrapStat(const UAbilitySystemComponent* Theirs, const TCHAR* Stat)
	{
		const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Theirs);
		return Cataclysm ? FMath::Max(0.0f, Cataclysm->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f)) : 0.0f;
	}
}

float ACataclysmMinion::TrapReplacesOldestMorePercentFor(const AActor* Player)
{
	return CataclysmWarTreesW2::TrapStat(UCataclysmTargeting::AbilitySystemOf(Player), TrapReplacesOldestMorePercentStat);
}

float ACataclysmMinion::TrapsMostActiveFor(const AActor* Player)
{
	return CataclysmWarTreesW2::TrapStat(UCataclysmTargeting::AbilitySystemOf(Player), TrapMostActiveStat);
}

float ACataclysmMinion::ScattershotChanceFor(const AActor* Player)
{
	return CataclysmWarTreesW2::TrapStat(UCataclysmTargeting::AbilitySystemOf(Player), TrapCopyOnPlaceChanceStat);
}

float ACataclysmMinion::ConcealedStunSecondsFor(const AActor* Player)
{
	return CataclysmWarTreesW2::TrapStat(UCataclysmTargeting::AbilitySystemOf(Player), TrapFirstTriggerStunSecondsStat);
}

float ACataclysmMinion::UnreservedTrapDrainPerSecondFor(const AActor* Player)
{
	return CataclysmWarTreesW2::TrapStat(UCataclysmTargeting::AbilitySystemOf(Player), TrapUnreservedDrainPerSecondStat);
}

float ACataclysmMinion::ReinforcedHousingCostFor(const AActor* Player)
{
	const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Player);
	const float Cost = CataclysmWarTreesW2::TrapStat(Theirs, TrapReuseFervourCostStat);
	return Cost > 0.0f
		? FMath::Max(0.0f, Cost - CataclysmWarTreesW2::TrapStat(Theirs, TrapReuseFervourCostLessStat))
		: -1.0f;
}

bool ACataclysmMinion::CoordinatedStrikeReachesEveryGadgetFor(const AActor* Player)
{
	return CataclysmWarTreesW2::TrapStat(UCataclysmTargeting::AbilitySystemOf(Player), CoordinatedStrikeAllGadgetsStat)
		> 0.0f;
}

bool ACataclysmMinion::PowerSurgeFor(const AActor* Player)
{
	return CataclysmWarTreesW2::TrapStat(UCataclysmTargeting::AbilitySystemOf(Player), GadgetPowerSurgeStat) > 0.0f;
}

void ACataclysmMinion::StepUnreservedSkillTrap(float StepSeconds)
{
	AActor* const Player = Summoner.Get();
	UAbilitySystemComponent* Theirs = IsValid(Player) ? UCataclysmTargeting::AbilitySystemOf(Player) : nullptr;
	if (!bSkillTrapUnreserved || !IsSkillTrap() || IsActorBeingDestroyed() || !Theirs
		|| !Theirs->GetSet<UCataclysmClassResourceAttributeSet>())
	{
		return;
	}
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const float Drain = UnreservedTrapDrainPerSecondFor(Player) * StepSeconds;
	const float Before = Theirs->GetNumericAttribute(Pool);
	if (Drain > 0.0f && Before > 0.0f)
	{
		const FCataclysmFervourSource FervourLogSource(Theirs, TEXT("unreserved skill trap"), /*bPerSecond=*/true);
		Theirs->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -FMath::Min(Drain, Before));
		FCataclysmWarFervour::NoteFervourSpentOrDrained(Theirs, Before - Theirs->GetNumericAttribute(Pool));
	}
	// AT 0 FERVOUR, EVERY TRAP PLACED THAT WAY GOES OFF AT ONCE, "simultaneously": gathered first, then each set off.
	if (Theirs->GetNumericAttribute(Pool) > 0.0f)
	{
		return;
	}
	TArray<TWeakObjectPtr<ACataclysmMinion>> Unreserved;
	for (ACataclysmMinion* Each : SkillTrapsOf(Player))
	{
		if (Each && Each->bSkillTrapUnreserved)
		{
			Unreserved.Add(Each);
		}
	}
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : Unreserved)
	{
		if (Each.IsValid())
		{
			Each->TriggerSkillTrap(nullptr);
		}
	}
}

static TAutoConsoleVariable<float> CVarGadgetIgnoreRoll(
	TEXT("Cataclysm.GadgetIgnoreRoll"),
	-1.0f,
	TEXT("Pins Redundant Systems' roll, 0-100. -1 rolls normally. 0 ignores whenever there is any chance to."),
	ECVF_Default);

bool ACataclysmMinion::RollToIgnoreAHit()
{
	if (!IsGadget() || !IsValid(Summoner))
	{
		return false;
	}
	const float Chance = SummonersGadgetStat(GadgetIgnoreHitChanceStat);
	if (Chance <= 0.0f)
	{
		return false;
	}
	const float Pinned = CVarGadgetIgnoreRoll.GetValueOnAnyThread();
	if ((Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f)) >= Chance)
	{
		return false;
	}
	if (UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner)))
	{
		Theirs->ActOnEvent(FName(TEXT("gadget_ignored_hit")), &TypeTags, /*EventAmount=*/0.0f, /*bLanded=*/true, this);
	}
	return true;
}

bool ACataclysmMinion::ShotsPassThroughWalls() const
{
	return SummonersGadgetStat(GadgetShotsPassThroughWallsStat) > 0.0f;
}

UCataclysmAbilitySystemComponent* ACataclysmMinion::PlayerItEvadesAs() const
{
	// NOUGHT FOR ANYTHING THAT IS NO GADGET, before the summoner is asked anything: see `SummonersGadgetStat`.
	return SummonersGadgetStat(GadgetsEvadeWithYourEvasionStat) > 0.0f && !UCataclysmSkillEffects::IsDead(Summoner)
		? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner))
		: nullptr;
}

bool ACataclysmMinion::StrikeWithItsPlayer(float Struck) const
{
	const UWorld* const World = GetWorld();
	const float Percent = Struck > 0.0f && World ? SummonersGadgetStat(StrikeWithGadgetsPercentStat) : 0.0f;
	if (Percent <= 0.0f || UCataclysmSkillEffects::IsDead(Summoner))
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	if (LastStruckWithItsPlayerAtSeconds >= 0.0
		&& Now - LastStruckWithItsPlayerAtSeconds < StrikeWithGadgetsEverySeconds - UE_KINDA_SMALL_NUMBER)
	{
		return false;
	}
	UCataclysmAbilitySystemComponent* const Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	// THE NEAREST TO THE PLAYER, NOT TO THE GADGET, and the enemy the gadget hit may be it.
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Summoner, Summoner->GetActorLocation(),
																  StrikeWithGadgetsReachCm))
	{
		if (Theirs && Enemy && !UCataclysmSkillEffects::IsDead(Enemy))
		{
			LastStruckWithItsPlayerAtSeconds = Now;
			Theirs->StrikeSettingOffNothing(Enemy, Struck * Percent / 100.0f, FName(TEXT("Army of One")));
			return true;
		}
	}
	return false;
}

void ACataclysmMinion::FillGadgetReadings(FCataclysmStatConditions& State) const
{
	const UWorld* World = GetWorld();
	if (!IsGadget() || !AbilitySystemComponent)
	{
		return;
	}
	const float Health = AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float Maximum = AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	State.GadgetHealthPercent = Maximum > 0.0f ? Health / Maximum * 100.0f : -1.0f;
	State.GadgetEmpoweredFervour = EmpoweredFervour;
	State.GadgetOverclockFervour = OverclockFervourDrained;
	State.SecondsSinceGadgetFellBelowQuarter =
		(World && FellBelowQuarterAtSeconds >= 0.0f) ? World->GetTimeSeconds() - FellBelowQuarterAtSeconds : -1.0f;
	State.bGadgetReprieved = bJuryRigged;
}

float ACataclysmMinion::HoldGadgetExtraReserve()
{
	const float Extra = IsGadget() ? SummonersGadgetStat(GadgetExtraReserveStat) : 0.0f;
	return Extra > 0.0f && UCataclysmCommand::HoldExtraReserve(Summoner, this, Extra, TEXT("Steady Power")) ? Extra : 0.0f;
}

float ACataclysmMinion::ReserveForEmpowerment(float NominalFervour, bool bFree, const TCHAR* Why)
{
	if (NominalFervour <= 0.0f || !IsValid(Summoner))
	{
		return -1.0f;
	}
	// RAPID DEPLOYMENT LOWERS THE RESERVE, never below nought; ITS FREE EMPOWERMENT RESERVES NOTHING.
	const float Reserve =
		bFree ? 0.0f : FMath::Max(0.0f, NominalFervour - SummonersGadgetStat(GadgetEmpowerCostLessStat));
	return UCataclysmCommand::HoldExtraReserve(Summoner, this, Reserve, Why) ? Reserve : -1.0f;
}

float ACataclysmMinion::Empower(float NominalFervour, float HealthPercentPerFervour, bool bFree)
{
	const float Reserved = ReserveForEmpowerment(NominalFervour, bFree, TEXT("Overcharge"));
	if (Reserved < 0.0f)
	{
		return 0.0f;
	}
	// THE WHOLE NOMINAL FIGURE COUNTED, A REDUCED OR FREE RESERVE INCLUDED.
	EmpoweredFervour += NominalFervour;
	if (AbilitySystemComponent && HealthPercentPerFervour > 0.0f)
	{
		const float Raise = 1.0f + HealthPercentPerFervour / 100.0f * NominalFervour;
		const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
		const FGameplayAttribute HealthNow = UCataclysmVitalAttributeSet::GetHealthAttribute();
		const float Maximum = AbilitySystemComponent->GetNumericAttribute(MaxHealth) * Raise;
		AbilitySystemComponent->SetNumericAttributeBase(MaxHealth, Maximum);
		AbilitySystemComponent->SetNumericAttributeBase(HealthNow,
			AbilitySystemComponent->GetNumericAttribute(HealthNow) * Raise);
		SpawnedMaxHealth = Maximum;
	}
	return Reserved;
}

float ACataclysmMinion::BeginOverclock(float NominalFervour, bool bFree)
{
	const float Reserved = ReserveForEmpowerment(NominalFervour, bFree, TEXT("Overclock"));
	if (Reserved < 0.0f)
	{
		return 0.0f;
	}
	OverclockFervourDrained += NominalFervour;
	return Reserved;
}

bool ACataclysmMinion::TryJuryRig()
{
	if (bJuryRigged || !IsGadget() || SummonersGadgetStat(GadgetSurvivesLethalOnceStat) <= 0.0f)
	{
		return false;
	}
	bJuryRigged = true;
	return true;
}

void ACataclysmMinion::StepGadgetReadings(float StepSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || !AbilitySystemComponent || StepSeconds <= 0.0f)
	{
		return;
	}
	const FGameplayAttribute HealthNow = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const float Maximum = AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Health = AbilitySystemComponent->GetNumericAttribute(HealthNow);

	// THE FALL BELOW A QUARTER, stamped on the step that first finds it there, again after a rise above (Last Stand).
	const bool bBelowQuarter = Maximum > 0.0f && Health < Maximum * 0.25f;
	if (bBelowQuarter && !bWasBelowQuarter)
	{
		FellBelowQuarterAtSeconds = World->GetTimeSeconds();
	}
	bWasBelowQuarter = bBelowQuarter;

	// POWER SURGE: a charge every 5 s, and at 5 a discharge, a shot at 40% at each enemy within the gadget's own reach
	// (ruled 2026-11-28), and the charges begin again. EVERY GADGET since 2026-12-21: a skill gadget casts its skill at
	// each, and a machine strikes each with its own blow. A full gadget that cannot fire now keeps its charges until it can.
	if (IsGadget() && PowerSurgeFor(Summoner))
	{
		PowerSurgeSeconds += StepSeconds;
		while (PowerSurgeSeconds >= PowerSurgeStackSeconds)
		{
			PowerSurgeSeconds -= PowerSurgeStackSeconds;
			PowerSurgeStacks = FMath::Min(PowerSurgeStacks + 1, PowerSurgeMostStacks);
		}
		FCataclysmWeaponSkill Skill;
		UCataclysmAbilitySystemComponent* Theirs = IsValid(Summoner)
			? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner)) : nullptr;
		if (PowerSurgeStacks >= PowerSurgeMostStacks && Theirs && CanFireAShot()
			&& (!IsSkillGadget() || (SkillGadgetsSkill(Skill) && !WaitsForAFire(Skill))))
		{
			PowerSurgeStacks = 0;
			const TArray<AActor*> InItsReach = IsSkillGadget()
				? UCataclysmTargeting::FindEnemiesInSphere(World, Summoner, GetActorLocation(), SkillGadgetReachCm(Skill))
				: HostilesWithinReach();
			for (AActor* Enemy : InItsReach)
			{
				Theirs->QueueGadgetShot(this, Enemy, PowerSurgeDischargeShare);
			}
			Theirs->DrainQueuedGadgetShotsAtTrapEnemies();
		}
	}

	// PERSISTENT SYSTEMS: above half and below full, a share of the maximum each second (ruled 2026-11-28).
	const float Regen = SummonersGadgetStat(GadgetRegenPercentAboveHalfStat);
	if (Regen > 0.0f && Maximum > 0.0f && Health > Maximum * 0.5f && Health < Maximum)
	{
		AbilitySystemComponent->ApplyModToAttribute(HealthNow, EGameplayModOp::Additive,
			FMath::Min(Maximum - Health, Maximum * Regen / 100.0f * StepSeconds));
	}
}

float ACataclysmMinion::SummonersGadgetStat(const TCHAR* Stat) const
{
	// THE GADGET TEST FIRST, so an imp, a mote and a trap ask their summoner nothing and are answered nought.
	if (!IsGadget() || !IsValid(Summoner))
	{
		return 0.0f;
	}

	// THE SUMMONER'S STAT LINE, WITH THIS GADGET'S TAGS. Nothing recorded for the stat answers the fallback of
	// nought, which is every summoner holding no such row.
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	return Theirs ? Theirs->StatForSkill(FName(Stat), TypeTags, 0.0f) : 0.0f;
}

TArray<AActor*> ACataclysmMinion::HostilesWithinReach() const
{
	return HostilesWithin(ReachCm);
}

TArray<AActor*> ACataclysmMinion::HostilesWithin(float Reach) const
{
	// THE SPHERE `AttackOnce` SEARCHES, nearest first and leaving out the dead, and then the brain's own measure
	// of reach. The header says why both.
	const FVector Here = GetActorLocation();
	TArray<AActor*> Within = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, Here, Reach);
	// To the edge of a thing a rule placed, which is as wide as it looks (2026-12-23).
	const float Furthest = Reach + ReachAllowanceCm;
	Within.RemoveAll([&Here, Furthest](const AActor* Each)
	{
		return !IsValid(Each) || FVector::Dist2D(Here, Each->GetActorLocation())
			> Furthest + FCataclysmPlacedThingRoom::SolidRadiusToward(Each, Here);
	});
	return Within;
}

TArray<AActor*> ACataclysmMinion::HostilesInSightWithin(float Reach) const
{
	TArray<AActor*> Within = HostilesWithin(Reach);
	Within.RemoveAll([this](const AActor* Each)
	{
		return !UCataclysmStrikeSkill::NoWallHides(Each, GetActorLocation(), this, Summoner.Get());
	});
	return Within;
}

AActor* ACataclysmMinion::MostHealthWithinReach() const
{
	return MostHealthWithin(ReachCm);
}

AActor* ACataclysmMinion::MostHealthWithin(float Reach, bool bOnlyInSight) const
{
	if (SummonersGadgetStat(GadgetsTargetMostHealthStat) <= 0.0f)
	{
		return nullptr;
	}

	// THE MOST HEALTH HELD NOW, AND OF TWO HOLDING THE SAME THE NEARER. The distance is compared by hand and not
	// left to the order the search answers in, so the rule for a tie is written where it is applied.
	const FVector Here = GetActorLocation();
	AActor* Most = nullptr;
	float MostHealth = 0.0f;
	double MostDistanceSquared = 0.0;
	for (AActor* Each : bOnlyInSight ? HostilesInSightWithin(Reach) : HostilesWithin(Reach))
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Each);
		const float Health =
			Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
		const double DistanceSquared = FVector::DistSquared2D(Here, Each->GetActorLocation());
		if (!Most || Health > MostHealth || (Health == MostHealth && DistanceSquared < MostDistanceSquared))
		{
			Most = Each;
			MostHealth = Health;
			MostDistanceSquared = DistanceSquared;
		}
	}
	return Most;
}

AActor* ACataclysmMinion::FurthestWithinReach() const
{
	if (!bTargetsTheFurthest)
	{
		return nullptr;
	}

	// THE FURTHEST ALONG THE FLOOR OF THOSE WITHIN REACH, AND OF TWO AT THE SAME DISTANCE THE EARLIER. Compared by
	// hand, as `MostHealthWithin` compares health, so the rule for a tie is written where it is applied.
	const FVector Here = GetActorLocation();
	AActor* FurthestFound = nullptr;
	double FurthestFoundDistanceSquared = 0.0;
	for (AActor* Each : HostilesWithinReach())
	{
		const double DistanceSquared = FVector::DistSquared2D(Here, Each->GetActorLocation());
		if (!FurthestFound || DistanceSquared > FurthestFoundDistanceSquared)
		{
			FurthestFound = Each;
			FurthestFoundDistanceSquared = DistanceSquared;
		}
	}
	return FurthestFound;
}

const TCHAR* ACataclysmMinion::GadgetVolleyEverySecondsStat = TEXT("gadget_volley_every_seconds");

float ACataclysmMinion::VolleyEverySeconds() const
{
	if (!IsGadget() || !IsValid(Summoner))
	{
		return 0.0f;
	}

	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	const FCataclysmStatInputs* Line =
		Theirs ? Theirs->GetStatInputs(FName(GadgetVolleyEverySecondsStat)) : nullptr;
	if (!Line)
	{
		return 0.0f;
	}

	// THE SHORTEST OF THE ROWS THAT REACH THIS GADGET. The header says why the rows are read and not their sum.
	// `ModifierApplies` is the pipeline's own test of a row's required tags, asked with this gadget's.
	float Seconds = 0.0f;
	for (const FCataclysmStatModifier& Row : Line->Modifiers)
	{
		if (Row.Bucket != ECataclysmStatBucket::Flat || Row.Value <= 0.0f
			|| !UCataclysmStatPipeline::ModifierApplies(Row, TypeTags, FCataclysmStatConditions()))
		{
			continue;
		}
		Seconds = Seconds <= 0.0f ? Row.Value : FMath::Min(Seconds, Row.Value);
	}
	return Seconds;
}

void ACataclysmMinion::GadgetStep(AActor* Character)
{
	ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(Character);

	// CREEPING MINES FIRST, for a skill trap and a War trap alike (V5a, ruled CM1). A War trap had no step before; this is
	// its one. IT CHOOSES HERE AND CREEPS IN `Tick`, in every frame.
	if (Gadget && Gadget->IsTrap() && !UCataclysmSkillEffects::IsDead(Gadget))
	{
		Gadget->ChooseWhatToCreepTo();
	}

	// A SCRAP TRAP'S STEP, AND NOTHING OF A GADGET'S (V5b1): it is a trap now.
	if (Gadget && Gadget->IsScrapTrap())
	{
		Gadget->StepScrapTrap();
		return;
	}

	// A SKILL TRAP'S STEP, BEFORE THE REFUSAL OF WHAT IS NOT A GADGET, because a trap is not one (ruled 2026-10-07) and
	// takes nothing of a gadget's step. Ruled 2026-10-19 (M4). Nothing for any other minion, a Spike Trap included.
	if (Gadget && Gadget->IsSkillTrap())
	{
		// AND CALCULATED CHAOS'S DRAIN, FIRST, so a trap that drains the pool to nought goes off on this step (window 2).
		Gadget->StepUnreservedSkillTrap(DeviceStepSeconds);
		if (IsValid(Gadget) && !Gadget->IsActorBeingDestroyed())
		{
			Gadget->StepSkillTrap();
		}
		return;
	}

	if (!Gadget || !Gadget->IsGadget() || UCataclysmSkillEffects::IsDead(Gadget))
	{
		return;
	}

	// NO DAMAGE AND THE DRAIN FIRST, because the drain can end the gadget and one it has just ended fires
	// nothing on this step. Ruled 2026-10-13, for "Your gadgets are invincible but lose 5% of their maximum HP
	// per second passively".
	if (!Gadget->StepNoDamageAndDrain())
	{
		return;
	}

	// AND ITS OWN READINGS: Overclock, the fall below a quarter, regeneration (the War trees' window 2, 2026-11-28).
	Gadget->StepGadgetReadings(DeviceStepSeconds);

	// WALKING ARSENAL (V5b3): whether it sets off after its summoner. It walks in `Tick`, in every frame. Nothing for a
	// gadget whose summoner holds no reach.
	Gadget->ChooseWhetherToFollow();

	// NOTHING IS FIRED BY A MACHINE THAT STILL UNFOLDS: see `SecondsToRise`.
	if (Gadget->IsStillRising())
	{
		return;
	}

	// THE COPY OF THE SUMMONER'S LAST SKILL, ON ITS OWN CLOCK, BEFORE THE VOLLEY, which returns early for a gadget
	// whose summoner holds no volley row. Ruled 2026-10-14. A copy's blows are the summoner's and do not come back on
	// the gadget, but a gadget a copy has somehow ended fires no volley on this step.
	Gadget->StepSkillCopy();
	if (UCataclysmSkillEffects::IsDead(Gadget))
	{
		return;
	}

	// AND A SKILL GADGET'S CAST OF ITS PLAYER'S SKILL, ON ITS OWN CLOCK. Ruled 2026-10-16. Nothing for a gadget that
	// is not one. After the copy, as the copy is before the volley, and for the same reason.
	Gadget->StepSkillGadget();
	if (UCataclysmSkillEffects::IsDead(Gadget))
	{
		return;
	}

	// THE VOLLEY'S CLOCK. Nothing for a gadget whose summoner holds no such row, which is every gadget until a
	// row is written.
	const float Seconds = Gadget->VolleyEverySeconds();
	if (Seconds <= 0.0f)
	{
		return;
	}
	const float Age = Gadget->GetGameTimeSinceCreation();

	// THE FIRST VOLLEY COMES ON THE FIRST STEP THAT FINDS AN ENEMY WITHIN REACH, AND THE SECONDS RUN FROM IT.
	// The coordinating session's judgement of 2026-10-13, changing what was first built, which waited the row's
	// whole seconds from the placing: a Bolt Turret stands 5 seconds, so it fired at most once, as it left.
	//
	// A STEP THAT FINDS NOBODY COSTS NOTHING: no volley is counted and no clock is started, however long the
	// gadget has stood. AND A GADGET THAT CANNOT ACT WAITS: its first volley is not lost, it comes on the first
	// step that finds an enemy within reach while the gadget can act. A gadget that comes to hold the row late
	// is under the same rule, because it has fired no volley yet.
	//
	// THIS IS ONE SEARCH OF ITS REACH ON EVERY STEP UNTIL THE FIRST VOLLEY, four a second, for a gadget of a
	// holder and for no other. It is the physics sphere issue #1547 took out of the brain's choice of target.
	if (!Gadget->bHasFiredAVolley)
	{
		if (UCataclysmSkillEffects::CannotAct(Gadget) || Gadget->VolleyTargets().IsEmpty())
		{
			return;
		}
		Gadget->bHasFiredAVolley = true;
		Gadget->LastVolleyAtAgeSeconds = Age;
		Gadget->FireVolley();
		return;
	}

	if (Age - Gadget->LastVolleyAtAgeSeconds < Seconds)
	{
		return;
	}

	// IT HAS COME ROUND AGAIN. The beat is kept from the first volley: the mark moves on by the row's seconds
	// and not to now, so a step that arrives late does not push the next volley back. A mark that is still a
	// whole period behind is brought to now; that is a gadget whose row grew shorter or was lost and held again.
	Gadget->LastVolleyAtAgeSeconds += Seconds;
	if (Age - Gadget->LastVolleyAtAgeSeconds >= Seconds)
	{
		Gadget->LastVolleyAtAgeSeconds = Age;
	}

	// A GADGET THAT CANNOT ACT FIRES NOTHING, as the brain fires nothing for it, and THIS volley is lost: only
	// the first one waits. A volley that comes round with nobody within reach is fired at nobody and the beat
	// goes on.
	if (UCataclysmSkillEffects::CannotAct(Gadget))
	{
		return;
	}
	Gadget->FireVolley();
}

bool ACataclysmMinion::VolleyCastsASkill() const
{
	return IsSkillGadget() || BoltedAttacks.ContainsByPredicate(
		[](const FBoltedAttack& Each) { return Each.Slot != ECataclysmAbilitySlot::None; });
}

TArray<AActor*> ACataclysmMinion::VolleyTargets() const
{
	if (!IsSkillGadget())
	{
		return HostilesWithinReach();
	}
	// WITHIN ITS SKILL'S REACH, as its own clock's cast aims (S4), and not its type row's.
	FCataclysmWeaponSkill Skill;
	const float Reach = SkillGadgetsSkill(Skill) && SkillGadgetMayCast(Skill) ? SkillGadgetReachCm(Skill) : 0.0f;
	if (Reach <= 0.0f)
	{
		return TArray<AActor*>();
	}
	return AsADeviceCasts(Skill).Params.bStrikesOneInTurn ? HostilesInSightWithin(Reach) : HostilesWithin(Reach);
}

FCataclysmCastOfAVolley ACataclysmMinion::CastOfAVolleyFor(int32 UseNumber) const
{
	if (!CastsVolley.IsValid())
	{
		return PlacedByACastOfAVolley;
	}
	FCataclysmCastOfAVolley Which;
	Which.Volley = CastsVolley;
	Which.CastNumber = UseNumber;
	return Which;
}

int32 ACataclysmMinion::FireVolley()
{
	// ONE THAT CASTS A SKILL WAITS WHILE ITS PLAYER'S ABILITY LIST IS LOCKED, as the casts of a player's death do (#2472):
	// `UCataclysmTriggeredSkill::Trigger` is refused inside another activation, and Phalanx Stance calls for this inside
	// its own. The end of that activation fires it (`UCataclysmAbilitySystemComponent::DrainWaitingGadgetVolleys`).
	if (VolleyCastsASkill())
	{
		UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner.Get()));
		if (Theirs && Theirs->KeepGadgetVolleyWhileLocked(this))
		{
			return 0;
		}
	}
	++VolleysFired;

	// WHOM EACH ATTACK IT FIRES HAS STRUCK, for the casts among them: its own first, then each bolted onto it.
	FCataclysmVolleyRecords Records;
	for (int32 Index = 0; Index <= BoltedAttacks.Num(); ++Index)
	{
		const TSharedPtr<FCataclysmVolley> Record = MakeShared<FCataclysmVolley>();
		Record->Sweeps = MakeShared<FCataclysmOneCastsSweeps>();
		Records.Add(Record);
	}

	// THE LIST IS TAKEN ONCE, BEFORE THE FIRST BLOW, which is what "simultaneously" means here: everybody within
	// reach as the volley begins.
	int32 Fired = 0;
	for (AActor* Each : VolleyTargets())
	{
		// ONE STRUCK EARLIER IN THIS VOLLEY MAY HAVE ENDED THIS ONE, or ended the gadget: a blow can set off
		// something that kills a neighbour, and a gadget takes the retaliation its own blow provokes.
		if (UCataclysmSkillEffects::IsDead(this))
		{
			break;
		}
		if (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each))
		{
			continue;
		}
		if (!IsSkillGadget())
		{
			AttackTargetInAVolley(Each, &Records);
			++Fired;
		}
		else if (Records[0]->HasStruck(Each))
		{
			// AN EARLIER CAST OF THIS VOLLEY STRUCK THIS ONE, so none is made for it; what is bolted on still fires at it.
			FireBoltedAttacksAt(Each, &Records);
		}
		else if (CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, Each, /*ShotDamageMultiplier=*/1.0f, &Records))
		{
			++Fired;
		}
	}
	return Fired;
}

const TCHAR* ACataclysmMinion::GadgetsCopyYourLastSkillStat = TEXT("gadgets_copy_your_last_skill");

bool ACataclysmMinion::StepSkillCopy()
{
	// NOTHING FOR A GADGET WHOSE SUMMONER HOLDS NO ROW, and nothing for anything that is not a gadget: an imp, a
	// mote and a Spike Trap are answered nought before their summoner is asked.
	if (SummonersGadgetStat(GadgetsCopyYourLastSkillStat) <= 0.0f)
	{
		return false;
	}
	const float Age = GetGameTimeSinceCreation();

	// BEFORE THE FIRST COPY, EVERY STEP TRIES, and the clock starts on the first copy that starts. See the header.
	if (!bHasCopiedASkill)
	{
		if (!CopySummonersLastSkill())
		{
			return false;
		}
		bHasCopiedASkill = true;
		LastSkillCopyAtAgeSeconds = Age;
		return true;
	}

	if (Age - LastSkillCopyAtAgeSeconds < SecondsBetweenSkillCopies)
	{
		return false;
	}

	// IT HAS COME ROUND AGAIN, and the beat is kept as the volley's is: the mark moves on by the 2 seconds and not to
	// now, and a mark still a whole period behind is brought to now. A BEAT THAT CASTS NOTHING IS PASSED OVER: the mark
	// has moved on all the same, so the next copy is 2 seconds later and not at the next step that could cast one.
	LastSkillCopyAtAgeSeconds += SecondsBetweenSkillCopies;
	if (Age - LastSkillCopyAtAgeSeconds >= SecondsBetweenSkillCopies)
	{
		LastSkillCopyAtAgeSeconds = Age;
	}
	return CopySummonersLastSkill();
}

AActor* ACataclysmMinion::SkillCopyTargetFor(const FCataclysmWeaponSkill& Skill) const
{
	const float SkillReachCm = SkillGadgetReachCm(Skill);
	if (SkillReachCm <= 0.0f)
	{
		return nullptr;
	}
	AActor* const Chosen = SkillCopyTarget();
	return Chosen && FVector::Dist2D(GetActorLocation(), Chosen->GetActorLocation())
			<= SkillReachCm + ReachAllowanceCm + FCataclysmPlacedThingRoom::SolidRadiusToward(Chosen, GetActorLocation())
		? Chosen
		: EnemyToCastAt(SkillReachCm, /*bOnlyInSight=*/false);
}

AActor* ACataclysmMinion::EnemyToCastAt(float SkillReachCm, bool bOnlyInSight) const
{
	if (AActor* const Healthiest = MostHealthWithin(SkillReachCm, bOnlyInSight))
	{
		return Healthiest;
	}
	const TArray<AActor*> Within = bOnlyInSight ? HostilesInSightWithin(SkillReachCm) : HostilesWithin(SkillReachCm);
	return Within.IsEmpty() ? nullptr : Within[0];
}

AActor* ACataclysmMinion::SkillCopyTarget() const
{
	// THE BRAIN'S OWN CHOICE, so "Your gadgets prioritize the highest HP enemy" and a Quarry mark reach the copy as
	// they reach the gadget's shot. Ruled 2026-10-14.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	AActor* Chosen = Brain ? Brain->ChooseTarget() : nullptr;
	if (!IsValid(Chosen) || UCataclysmSkillEffects::IsDead(Chosen))
	{
		return nullptr;
	}

	// AND ONLY WHILE IT STANDS WITHIN THIS GADGET'S REACH, BY THE BRAIN'S OWN MEASURE: a choice beyond it is one the
	// gadget does not fire at either, because a gadget does not walk. See `HostilesWithinReach`.
	return FVector::Dist2D(GetActorLocation(), Chosen->GetActorLocation())
			<= ReachCm + ReachAllowanceCm + FCataclysmPlacedThingRoom::SolidRadiusToward(Chosen, GetActorLocation())
		? Chosen
		: nullptr;
}

bool ACataclysmMinion::CopySummonersLastSkill()
{
	AActor* const Caster = Summoner.Get();
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Caster));
	const FCataclysmWeaponSkill* Recorded = Theirs ? Theirs->SkillGadgetsCopy() : nullptr;
	if (!Recorded)
	{
		return false;
	}
	// THE ROW AS IT WAS USED, whether or not the summoner still holds it: the coordinating session's ruling of
	// 2026-10-14 (option B). Copied, because starting a skill may change what the record holds.
	const FCataclysmWeaponSkill Skill = *Recorded;
	return CastSkillCopy(Skill);
}

const TCHAR* ACataclysmMinion::EldestGadgetCastsEverySkillStat = TEXT("eldest_gadget_casts_every_skill");

bool ACataclysmMinion::EldestGadgetCastsEverySkillFor(const AActor* Player)
{
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	return Theirs
		&& Theirs->StatForSkill(FName(EldestGadgetCastsEverySkillStat), FGameplayTagContainer(), 0.0f) > 0.0f;
}

ACataclysmMinion* ACataclysmMinion::EldestGadgetOf(const AActor* Player)
{
	ACataclysmMinion* Eldest = nullptr;
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Player))
	{
		ACataclysmMinion* Each = Cast<ACataclysmMinion>(Follower);
		if (!IsValid(Each) || Each->IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(Each)
			|| !(Each->IsGadget() || Each->IsSkillGadget()))
		{
			continue;
		}
		if (!Eldest || Each->SpawnOrder < Eldest->SpawnOrder)
		{
			Eldest = Each;
		}
	}
	return Eldest;
}

bool ACataclysmMinion::CastSkillCopy(const FCataclysmWeaponSkill& Skill)
{
	// A GADGET, standing and able to act, OF A SUMMONER THAT IS STILL HERE AND ALIVE.
	AActor* const Caster = Summoner.Get();
	if (!(IsGadget() || IsSkillGadget()) || UCataclysmSkillEffects::IsDead(this) || UCataclysmSkillEffects::CannotAct(this)
		|| !IsValid(Caster) || UCataclysmSkillEffects::IsDead(Caster))
	{
		return false;
	}
	// ONE THE SKILL REACHES FROM HERE, 2026-12-23, and not only one this gadget's own attack reaches.
	AActor* Target = SkillCopyTargetFor(Skill);
	if (!Target)
	{
		return false;
	}
	// ASKED WHETHER A ROW MAY CAST IT AGAIN, as when the copy was recorded.
	if (!UCataclysmTriggeredSkill::RepeatsFromARow(Skill))
	{
		return false;
	}

	// GRANTED TO THE SUMMONER FOR ONE USE, FREE, FROM HERE, AT THE TARGET, AT THE WHOLE OF ITS DAMAGE.
	const FVector From = GetActorLocation();
	if (!UCataclysmTriggeredSkill::Trigger(Caster, AsThisGadgetCasts(Skill), Target->GetActorLocation(), /*DamageShare=*/1.0f,
										   /*bPaysCost=*/false, &From, /*CastBy=*/this))
	{
		return false;
	}
	++SkillCopiesMade;
	return true;
}

// ==========================================================================
// The skill gadget. Ruled 2026-10-16 (S1-S14); the header carries the rulings.
// ==========================================================================

const TCHAR* ACataclysmMinion::SkillGadgetTypeName = TEXT("SkillGadget");

namespace
{
	/**
	 * How far short of its clock a skill gadget's step may come and still cast, in seconds. A clock read from a world
	 * whose time has been added up in floating point can fall a hair short of the figure it was built to equal; a
	 * thousandth of a second is far inside the quarter-second step.
	 */
	constexpr float SkillGadgetClockAllowanceSeconds = 0.001f;
}

ACataclysmMinion* ACataclysmMinion::PlaceSkillGadget(AActor* Player, ECataclysmAbilitySlot Slot,
													 const FVector& Location)
{
	if (!IsValid(Player) || Slot == ECataclysmAbilitySlot::None)
	{
		return nullptr;
	}

	// AND THE POOL MUST HOLD ITS RESERVE, issue #2787: when it cannot, nothing is placed. The press asks the same question
	// first, and with no room moves every gadget instead (V5g), so a move never reaches this function.
	const float Reserve = SkillGadgetReserveFor(Player, Slot);
	if (!UCataclysmCommand::HasRoomToReserve(Player, Reserve))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("%s has no room in its pool for a skill gadget reserving %.0f Fervour, so none was placed."),
			*Player->GetName(), Reserve);
		return nullptr;
	}

	// A LIFETIME OF A SECOND, TAKEN AWAY AT ONCE BELOW. `Spawn` refuses nought, and the engine's `SetLifeSpan(0)` is
	// "never expires", which is S8's "no lifespan".
	ACataclysmMinion* Placed =
		Spawn(Player, Location, /*Lifetime=*/1.0f, /*bBurns=*/false, FString(SkillGadgetTypeName));
	if (!Placed)
	{
		return nullptr;
	}
	if (Placed->TypeName != SkillGadgetTypeName || !Placed->IsGadget())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("The minion type '%s' is missing or is not a gadget, so no skill gadget was placed. Run "
				 "tools/generate_datatable_assets.py."), SkillGadgetTypeName);
		Placed->Destroy();
		return nullptr;
	}
	Placed->SetLifeSpan(0.0f);

	Placed->SkillGadgetSlot = Slot;
	Placed->SkillGadgetPlacedAtSeconds = Placed->GetWorld()->GetTimeSeconds();
	UCataclysmCommand::HoldReserve(Player, Placed, Reserve);
	Placed->HoldGadgetExtraReserve();

	// AND THE PLAYER IS TOLD, with the gadget's tags and the gadget, as a trap's placing is told: the event a gadget's
	// placing had none of until slice C (2026-11-24). Then the Saboteur's Fervour for it, after the reserve is held, so
	// the gain is clamped to what the pool may hold with the new gadget's reserve taken out. A press that MOVES the
	// slot's standing gadget never reaches this function, so a move is no placing and earns nothing.
	if (UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)))
	{
		const FGameplayTagContainer GadgetTags = Placed->TypeTags;
		Theirs->ActOnEvent(FName(TEXT("gadget_placed")), &GadgetTags, /*EventAmount=*/0.0f,
						   /*bLanded=*/true, Placed);
		// AND `device_placed`, BESIDE IT: placing a trap or a gadget, one event for either. The Saboteur's device
		// conditions, 2026-11-25 (the coordinating session's ruling), for Razor Instincts, "+3% evasion chance per point
		// for 3 seconds after placing a trap or gadget": one row on one event, so one placing grants one stack.
		Theirs->ActOnEvent(FName(TEXT("device_placed")), &GadgetTags, /*EventAmount=*/0.0f,
						   /*bLanded=*/true, Placed);
		FCataclysmWarFervour::GainOnGadgetPlaced(Theirs, GadgetTags);
	}
	// AND BOLTED ONTO THE NEAREST GADGET WITHIN REACH, AFTER IT IS PLACED AND TOLD (Bolted Together, V5c, BT2): the one
	// it bolted onto is answered, because this one is gone.
	if (ACataclysmMinion* Into = BoltOnPlacing(Placed))
	{
		return Into;
	}
	return Placed;
}

float ACataclysmMinion::SkillGadgetReserveFor(const AActor* Player, ECataclysmAbilitySlot Slot)
{
	// THE SLOT SKILL'S LEVEL FIRST, ON THE STATED FIGURE, AND THE COMMANDER'S REDUCTIONS AFTER, as a summon's reserve is
	// worked out (`FervourReserveFor` in CataclysmSkillTemplates.cpp). Issue #2802.
	const float Stated =
		SkillGadgetFervourReserve * static_cast<float>(UCataclysmSkillLevels::CostFactorOfSlot(Player, Slot));
	return UCataclysmCommand::ReserveFor(Player, Stated, TagsOfType(SkillGadgetTypeName));
}

bool ACataclysmMinion::IsSkillGadget() const
{
	return SkillGadgetSlot != ECataclysmAbilitySlot::None && IsGadget();
}

void ACataclysmMinion::MoveGadgetTo(const FVector& Location)
{
	// MOVED, NOT REPLACED: its health, its clock and its age are its own and stay. S6.
	const FVector Was = GetActorLocation();
	// AND ON GROUND: pointed over a town's depth, it goes to the nearest.
	SetActorLocation(UCataclysmMovement::NearestGround(GetWorld(), Location, UCataclysmTargeting::BodyRadiusOf(this)),
					 /*bSweep=*/false, /*OutSweepHitResult=*/nullptr, ETeleportType::TeleportPhysics);

	// AN INSTANT RELOCATION, not ground walked. Issue #2388.
	UCataclysmMovement::NoteRelocatedInstantly(this, Was);
	SkillGadgetPlacedAtSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
}

int32 ACataclysmMinion::MoveEveryGadgetOf(AActor* Player, const FVector& Point)
{
	TArray<ACataclysmMinion*> Gadgets = DevicesOf(Player);
	Gadgets.RemoveAll([](const ACataclysmMinion* Each) { return !Each->IsGadget(); });
	Gadgets.Sort([](const ACataclysmMinion& A, const ACataclysmMinion& B) { return A.SpawnOrder < B.SpawnOrder; });
	const int32 Count = Gadgets.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FVector At = Point;
		if (Count > 1)
		{
			const float Radians = 2.0f * UE_PI * static_cast<float>(Index) / static_cast<float>(Count);
			At += FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * GadgetMoveRingRadiusCm;
		}
		Gadgets[Index]->MoveGadgetTo(At);
	}
	// AND WITH BOLTED TOGETHER HELD, WHAT LANDED WITHIN REACH BOLTS INTO THE FIRST PLACED (V5c, BT2).
	BoltAfterMove(Player, Gadgets);
	return Count;
}

int32 ACataclysmMinion::PullOtherGadgetsTo(AActor* Player, ACataclysmMinion* Placed)
{
	if (!IsValid(Placed))
	{
		return 0;
	}
	TArray<ACataclysmMinion*> Gadgets = DevicesOf(Player);
	Gadgets.RemoveAll([Placed](const ACataclysmMinion* Each) { return !Each->IsGadget() || Each == Placed; });
	Gadgets.Sort([](const ACataclysmMinion& A, const ACataclysmMinion& B) { return A.SpawnOrder < B.SpawnOrder; });
	const FVector Point = Placed->GetActorLocation();
	const int32 Count = Gadgets.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Radians = 2.0f * UE_PI * static_cast<float>(Index) / static_cast<float>(FMath::Max(1, Count));
		Gadgets[Index]->MoveGadgetTo(Point + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * GadgetMoveRingRadiusCm);
	}
	// AND WITH BOLTED TOGETHER HELD, WHAT LANDED WITHIN REACH BOLTS, as after every move.
	BoltAfterMove(Player, Gadgets);
	return Count;
}

bool ACataclysmMinion::TypeIsAGadget(const FString& InTypeName)
{
	const FGameplayTagContainer Tags = TagsOfType(InTypeName);
	const FGameplayTag Deployable = DeployableTag();
	const FGameplayTag Trap = TagOfATrap();
	return Deployable.IsValid() && Tags.HasTagExact(Deployable) && !(Trap.IsValid() && Tags.HasTagExact(Trap));
}

float ACataclysmMinion::SecondsSinceSkillGadgetPlaced() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.0f, World->GetTimeSeconds() - SkillGadgetPlacedAtSeconds) : 0.0f;
}

bool ACataclysmMinion::SkillGadgetsSkill(FCataclysmWeaponSkill& Out) const
{
	// WHAT THE PLAYER'S WEAPON SLOTS HOLD NOW for the slot, as the bar and the press read it.
	const UCataclysmWeaponSlotsComponent* Slots =
		IsValid(Summoner) ? Summoner->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
	const ECataclysmAbilitySlot Slot = SkillGadgetSlot;
	const FCataclysmWeaponSkill* Held = Slots && Slot != ECataclysmAbilitySlot::None
		? Slots->GetAvailableSkills().FindByPredicate(
			  [Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; })
		: nullptr;
	if (!Held)
	{
		return false;
	}
	Out = *Held;
	return true;
}

float ACataclysmMinion::SkillGadgetSecondsBetweenCasts(const FCataclysmWeaponSkill& Skill) const
{
	// THE ROW'S OWN COOLDOWN WHEN IT STATES ONE, AND ITS SLOT'S WHEN IT DOES NOT, as `HeldSkillsToTrigger` reads it.
	// THROUGH THE PLAYER'S COOLDOWN ROWS WITH THE SKILL'S OWN TAGS, so "Ultimate cooldowns increased" reaches the
	// Ultimate gadget. NOT `GetBaseCooldown`: Mana Weaver's ten-piece answers nought there for the Ultimate (S2).
	const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Summoner);
	const float Base = Skill.Cooldown >= 0.0f
		? Skill.Cooldown
		: UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(),
										   UCataclysmWeaponSkills::DesignedSlotOf(Skill)).Cooldown;
	// WITH THE SKILL'S EFFECTIVE TAGS, which the summoner's worn tag rows change. Ruled by the owner 2026-12-09.
	const float AfterRows = UCataclysmGameplayAbility::CooldownAfterReduction(
		Theirs, Base, UCataclysmAbilitySystemComponent::EffectiveTagsIn(Skill.Tags, Theirs));

	// AND SHORTENED BY "Gadgets fire 20%-40% faster" (S3), as a minion's interval is shortened by attack speed: one
	// over one plus the increases, with this gadget's type tags, the reading `UCataclysmCommand` makes for a swing.
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Theirs);
	// WITH THIS GADGET NAMED, so its own readings (Overclock, Last Stand, Jury Rigged) reach the rows on its attack speed
	// (the War trees' window 2, 2026-11-28), as the pricing of its blow names it.
	UCataclysmAbilitySystemComponent::FPricingASkillGadgetsBlow Naming(
		const_cast<UCataclysmAbilitySystemComponent*>(Cataclysm), this);
	const float Faster = Cataclysm
		? FMath::Max(0.0f, Cataclysm->IncreasesForStat(FName(TEXT("minion_attack_speed")), TypeTags))
		: 0.0f;
	Naming.End();

	// THE BASIC ATTACK'S CLOCK IS THE PLAYER'S SWING INTERVAL, "once per basic attack cooldown" (stack 2, item 1;
	// S2): `SecondsBetweenSwingsFor` of the player, shortened by the fire-rate row as the keyed clock is. Its slot
	// table's cooldown is nought and states no wait. NOUGHT, "never swing", STAYS NOUGHT, which `StepSkillGadget`
	// reads as never cast. The player's own Cripple reaches it, because it is read off the player's avatar.
	const ECataclysmAbilitySlot Designed = UCataclysmWeaponSkills::DesignedSlotOf(Skill);
	if (Designed == ECataclysmAbilitySlot::BasicAttack)
	{
		const float Swing = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Cataclysm);
		return Swing > 0.0f ? Swing / (1.0f + Faster) : 0.0f;
	}

	// A SKILL WITH NO COOLDOWN, A HEAVY SINCE 2026-12-16, ONCE PER ITS USE TIME: "fires your heavy attack ... once per
	// heavy attack use time" (Enchantments Positive row 68, ruled by the coordinating session that day). The player's
	// swing with the skill's effective tags times its Use Time, the time a use of it takes, shortened by the fire-rate
	// row as the basic gadget's clock is. Not the Aura, which is a toggle. Nought, a player who never swings, stays
	// nought, never cast.
	if (Base <= 0.0f && Designed != ECataclysmAbilitySlot::Aura)
	{
		const float UseTime = Skill.UseTime > 0.0f
			? Skill.UseTime
			: UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(), Designed).UseTime;
		const float Swing = Cataclysm
			? UCataclysmBasicAttack::SecondsBetweenSwingsForTags(
				  Cataclysm, UCataclysmAbilitySystemComponent::EffectiveTagsIn(Skill.Tags, Theirs))
			: 0.0f;
		return Swing > 0.0f ? Swing * UseTime / (1.0f + Faster) : 0.0f;
	}
	return AfterRows / (1.0f + Faster);
}

namespace
{
	/** Whether a skill leaves a mark to return to and is no movement skill: Echo. */
	bool LeavesAnImage(const FCataclysmWeaponSkill& Skill)
	{
		return Skill.Shape == ECataclysmSkillShape::Movement
			&& Skill.Params.MovementMode == ECataclysmMovementMode::Recall
			&& UCataclysmWeaponSkills::DesignedSlotOf(Skill) != ECataclysmAbilitySlot::Movement;
	}

	/** Whether a skill strikes and may be used only while an enemy in its reach burns: Touch Off. */
	bool NeedsABurningEnemy(const FCataclysmWeaponSkill& Skill)
	{
		return Skill.Shape == ECataclysmSkillShape::Strike
			&& UCataclysmShapeParamRows::ListHolds(Skill.Params.Requires, TEXT("Burning"));
	}

	/** Defined further down, where the devices' own slots are read. */
	const FCataclysmWeaponSkill* SkillHeldOn(const AActor* Player, ECataclysmAbilitySlot Slot);

	bool Burns(const AActor* Enemy)
	{
		const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
		return IsValid(Enemy) && Burn.IsValid() && UCataclysmSkillEffects::HasTag(Enemy, Burn);
	}

	/** The damage type a skill's effects are drawn in, as `UCataclysmSkillTemplate::TypeItsEffectsAreDrawnAs` answers it. */
	FName TypeDrawnFor(const AActor* Player, const FCataclysmWeaponSkill& Skill)
	{
		const FGameplayTag Element = FGameplayTag::RequestGameplayTag(TEXT("Element"), /*ErrorIfNotFound=*/false);
		for (const FGameplayTag& Each : Skill.Tags)
		{
			if (Element.IsValid() && Each != Element && Each.MatchesTag(Element))
			{
				return UCataclysmCastEffect::DamageTypeFor(Player, Each);
			}
		}
		return UCataclysmCastEffect::DamageTypeFor(Player, FGameplayTag());
	}
}

bool ACataclysmMinion::StaysAnOrdinarySkill(const FCataclysmWeaponSkill& Skill)
{
	return Skill.Shape == ECataclysmSkillShape::Movement
		&& UCataclysmWeaponSkills::DesignedSlotOf(Skill) != ECataclysmAbilitySlot::Movement
		&& (Skill.Params.MovementMode == ECataclysmMovementMode::Swap
			|| Skill.Params.MovementMode == ECataclysmMovementMode::Inside);
}

bool ACataclysmMinion::HeldAsAnAura(const FCataclysmWeaponSkill& Skill)
{
	// THE SELF BUFFS WITH A CONDITION ARE THE TWO THAT COULD NOT BE CAST BEFORE, Slipstream and Unbroken; the others are
	// still granted by the gadget's clock for their own time.
	return LeavesAnImage(Skill)
		|| (Skill.Shape == ECataclysmSkillShape::SelfBuff && !Skill.Params.Requires.IsEmpty());
}

FCataclysmWeaponSkill ACataclysmMinion::AsItsAura(const FCataclysmWeaponSkill& Held) const
{
	FCataclysmWeaponSkill Aura = AsThisGadgetCasts(Held);
	FCataclysmSkillShapeParams& Params = Aura.Params;
	if (Aura.Shape == ECataclysmSkillShape::SelfBuff)
	{
		Params.bHeldByItsGadget = true;
		// "WHILE THE PLAYER STAYS WITHIN 8 M": the circle is what a step must not leave, so a step inside it costs nothing.
		if (UCataclysmShapeParamRows::ListHolds(Params.Requires, TEXT("Stationary")))
		{
			Params.Requires.Reset();
		}
		return Aura;
	}

	// WHAT ONE USE DEALS IN ALL TO AN ENEMY THAT STAYS, its burst and its ground, spread over the seconds to the next: 200% of
	// a hit over 4.8 s for Echo, 42% a second.
	const float Every = SkillGadgetSecondsBetweenCasts(Held);
	const float OneUse = 100.0f + FMath::Max(0.0f, Params.GroundPercent * Params.GroundDuration);
	Params.bOnlyItsGround = true;
	Params.GroundPercent = Every > 0.0f ? OneUse / Every : 0.0f;
	Params.GroundDuration = Every + AurasGroundOverlapSeconds;
	// AS WIDE AS THE BURST, which "Gadgets have 20%-40% increased attack range" has widened.
	Params.GroundRadiusCm = FMath::Max(Params.GroundRadiusCm, Params.RadiusCm);
	return Aura;
}

bool ACataclysmMinion::AuraStands() const
{
	const AActor* const Player = Summoner.Get();
	const UCataclysmAbilitySystemComponent* const Theirs =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	return IsSkillGadget() && !IsActorBeingDestroyed() && !UCataclysmSkillEffects::IsDead(this)
		&& !UCataclysmSkillEffects::CannotAct(this) && IsValid(Player) && !UCataclysmSkillEffects::IsDead(Player) && Theirs
		&& Theirs->SlotIsASkillGadget(SkillGadgetSlot);
}

bool ACataclysmMinion::HoldsInItsAura(const AActor* Who, FName SkillRow) const
{
	FCataclysmWeaponSkill Held;
	return IsValid(Who) && Who == Summoner.Get() && AuraStands() && SkillGadgetsSkill(Held) && HeldAsAnAura(Held)
		&& Held.RowName == SkillRow
		&& FVector::Dist2D(GetActorLocation(), Who->GetActorLocation()) <= SkillGadgetSelfBuffReachCm + ReachAllowanceCm;
}

bool ACataclysmMinion::StepItsAura(const FCataclysmWeaponSkill& Held)
{
	const float Every = SkillGadgetSecondsBetweenCasts(Held);
	if (!AuraStands() || Every <= 0.0f)
	{
		EndItsAura();
		return false;
	}
	AActor* const Player = Summoner.Get();
	const float Age = GetGameTimeSinceCreation();
	const bool bClockHasRun = !bSkillGadgetHasCast
		|| Age - LastSkillGadgetCastAtAgeSeconds >= Every - SkillGadgetClockAllowanceSeconds;

	// WITH THE TAGS EVERY CAST OF A GADGET CARRIES, so the rows that raise a gadget's damage raise its aura's.
	FCataclysmWeaponSkill Aura = AsItsAura(Held);
	Aura.Tags.AddTag(DeployableTag());
	if (TagOfAGadget().IsValid())
	{
		Aura.Tags.AddTag(TagOfAGadget());
	}

	if (Aura.Shape == ECataclysmSkillShape::SelfBuff)
	{
		// THE BUFF, WHENEVER THE PLAYER STANDS IN THE CIRCLE WITHOUT IT. It ends itself when they leave.
		ShowAurasRing(Held, SkillGadgetSelfBuffReachCm);
		if (!StartPlayersSkillFromHere(Player, Aura, /*SkillReachCm=*/0.0f))
		{
			return false;
		}
	}
	else
	{
		// THE GROUND, ON THE GADGET'S CLOCK, AND AGAIN AT ONCE WHERE THE GADGET HAS MOVED TO. GROUND THAT IS GONE BEFORE ITS TIME
		// WAITS FOR THE CLOCK: a row that lets the player hold only one persistent area ended it.
		ShowAurasImage(Held);
		ACataclysmGroundZone* const Lying = AurasGround.Get();
		const bool bLeftBehind = IsValid(Lying)
			&& FVector::Dist2D(Lying->GetActorLocation(), GetActorLocation()) > AurasGroundFollowsAtCm;
		if (!bClockHasRun && !bLeftBehind)
		{
			return false;
		}
		// THAT ROW DOES NOT END THIS GADGET'S OWN PATCH FOR ITS NEXT ONE: `TakeItsAurasGround` takes the sweeps over from it and
		// ends it. Ended here, a gadget that walks would lay ground that is gone before its first sweep.
		if (IsValid(Lying))
		{
			Lying->bIsNotAPersistentArea = true;
		}
		const FVector Here = GetActorLocation();
		const bool bLaid = StartPlayersSkillFromHere(Player, Aura, /*SkillReachCm=*/0.0f, /*AimedAt=*/nullptr, &Here);
		if (IsValid(Lying))
		{
			Lying->bIsNotAPersistentArea = false;
		}
		if (!bLaid)
		{
			return false;
		}
		if (!bClockHasRun)
		{
			return true;
		}
	}
	++SkillGadgetCastsMade;
	UCataclysmMinionBodyComponent::Strikes(*this, /*Target=*/nullptr);
	bSkillGadgetHasCast = true;
	LastSkillGadgetCastAtAgeSeconds = Age;

	// AND WHAT IS BOLTED ONTO IT FIRES WITH ITS CLOCK, as it does behind a cast: at an enemy in the burning ground.
	if (Aura.Shape != ECataclysmSkillShape::SelfBuff)
	{
		FireBoltedAttacksAt(EnemyToCastAt(SkillGadgetReachCm(Held), /*bOnlyInSight=*/false));
	}
	return true;
}

void ACataclysmMinion::TakeItsAurasGround(ACataclysmGroundZone* Laid)
{
	ACataclysmGroundZone* const Earlier = AurasGround.Get();
	if (!IsValid(Laid) || Laid == Earlier)
	{
		return;
	}
	AurasGround = Laid;
	if (!IsValid(Earlier))
	{
		return;
	}
	// ONE SWEEP A SECOND, whichever patch makes it. THE EARLIER ONE IS LEFT TO FADE UNDER THE NEW ONE when both lie in one
	// place, so the fire does not go out for a moment; one the gadget has walked away from goes at once.
	Laid->KeepTheSweepsOf(Earlier);
	if (FVector::Dist2D(Laid->GetActorLocation(), Earlier->GetActorLocation()) > AurasGroundFollowsAtCm)
	{
		Earlier->Destroy();
	}
	else
	{
		Earlier->SetLifeSpan(AurasGroundOverlapSeconds);
	}
}

void ACataclysmMinion::ShowAurasImage(const FCataclysmWeaponSkill& Skill)
{
	const ACharacter* const Player = Cast<ACharacter>(Summoner.Get());
	UWorld* const World = GetWorld();
	if (!Player || !World)
	{
		return;
	}
	// IT STANDS ON THE FLOOR AT THE GADGET, as high as the player's own middle is, and goes where the gadget goes.
	const float HalfHeightCm = Player->GetCapsuleComponent() ? Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector Stands =
		CataclysmEffectPlacement::OnTheFloor(World, GetActorLocation()) + FVector(0.0f, 0.0f, HalfHeightCm);
	if (ACataclysmRecallMarker* const Image = AurasImage.Get())
	{
		Image->SetActorLocation(Stands);
		return;
	}
	// THE BURNING IMAGE ECHO ITSELF LEAVES (`UCataclysmMovementSkill::LeaveMarkAt`), with no end of its own.
	ACataclysmRecallMarker* const Image =
		ACataclysmRecallMarker::DrawAt(World, Summoner.Get(), Stands, HalfHeightCm, /*Seconds=*/1.0f);
	AurasImage = Image;
	if (!Image)
	{
		return;
	}
	Image->SetLifeSpan(0.0f);
	if (FCataclysmSkillVisuals::HasOwn(Skill.RowName))
	{
		const FName Type = TypeDrawnFor(Player, Skill);
		if (FCataclysmSkillBodies::StandIn(*Image, *Player, Type) && Image->Disc)
		{
			Image->Disc->SetVisibility(false);
		}
		FCataclysmSkillVisuals::BeginLasting(Image, Skill.RowName, Type, ECataclysmVisualMoment::Mark);
	}
}

void ACataclysmMinion::ShowAurasRing(const FCataclysmWeaponSkill& Skill, float WithinCm)
{
	if (bAurasLooksBegun)
	{
		return;
	}
	// ITS DAMAGE TYPE'S OWN LOOK, which hangs on the gadget and so goes where that goes (2026-12-23).
	const FName Type = TypeDrawnFor(Summoner.Get(), Skill);
	const FName Row = FCataclysmSkillVisuals::ForType(TEXT("Device"), Type);
	if (FCataclysmSkillVisuals::HasFor(Row, ECataclysmVisualMoment::DeviceHolds))
	{
		AurasLooks = FCataclysmSkillVisuals::BeginLasting(this, Row, Type, ECataclysmVisualMoment::DeviceHolds, /*On=*/nullptr, NAME_None,
														  FVector::ZeroVector, WithinCm, /*bFromADevice=*/true);
		// WITH TOO MANY THERE ALREADY NONE BEGINS, and the plain ring stands until one does.
		bAurasLooksBegun = FCataclysmSkillVisuals::AnyBegan(AurasLooks);
		if (bAurasLooksBegun)
		{
			if (ACataclysmTelegraphMarker* const Plain = AurasRing.Get())
			{
				Plain->Dismiss();
				AurasRing.Reset();
			}
			return;
		}
	}
	const FVector Lies = CataclysmEffectPlacement::OnTheFloor(GetWorld(), GetActorLocation());
	if (ACataclysmTelegraphMarker* const Ring = AurasRing.Get())
	{
		Ring->SetActorLocation(Lies);
		return;
	}
	FLinearColor Primary;
	FLinearColor Secondary;
	const FString Hex = UCataclysmElementVisuals::ColoursFor(Type, Primary, Secondary)
		? Primary.ToFColor(/*bSRGB=*/true).ToHex().Left(6)
		: FString(TEXT("FF7A1A"));
	AurasRing = ACataclysmTelegraphMarker::ShowAuraRing(this, Lies, WithinCm, *Hex);
}

void ACataclysmMinion::EndItsAura()
{
	if (ACataclysmGroundZone* const Ground = AurasGround.Get())
	{
		Ground->Destroy();
	}
	if (ACataclysmRecallMarker* const Image = AurasImage.Get())
	{
		Image->Destroy();
	}
	if (ACataclysmTelegraphMarker* const Ring = AurasRing.Get())
	{
		Ring->Dismiss();
	}
	AurasGround.Reset();
	AurasImage.Reset();
	AurasRing.Reset();
	FCataclysmSkillVisuals::EndLasting(AurasLooks);
	bAurasLooksBegun = false;
}

void ACataclysmMinion::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A WORLD BEING TORN DOWN TAKES THEM WITH IT, as `ACataclysmEnemyCharacter::EndPlay` reasons.
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		EndItsAura();
		// TAKEN AWAY IN THE MIDDLE OF A CHARGE: a look that is an actor of its own would stay behind.
		FCataclysmSkillVisuals::EndLasting(ChargeLooks);
	}
	Super::EndPlay(EndPlayReason);
}

bool ACataclysmMinion::AnEnemyBurnsWithin(float WithinCm) const
{
	return WithinCm > 0.0f
		&& HostilesWithin(WithinCm).ContainsByPredicate([](const AActor* Each) { return Burns(Each); });
}

bool ACataclysmMinion::WaitsForAFire(const FCataclysmWeaponSkill& Skill) const
{
	return NeedsABurningEnemy(Skill) && !AnEnemyBurnsWithin(SkillGadgetReachCm(Skill));
}

bool ACataclysmMinion::MayGiveTheBuff(const AActor* Player, const UCataclysmAbilitySystemComponent& Theirs,
									  const FCataclysmWeaponSkill& Skill) const
{
	const bool bOneForAll = Skill.Params.bHeldByItsGadget || !Skill.Params.Requires.IsEmpty();
	if (!IsValid(Player)
		|| (!(bOneForAll && IsSkillTrap())
			&& FVector::Dist2D(GetActorLocation(), Player->GetActorLocation())
				> SkillGadgetSelfBuffReachCm + ReachAllowanceCm))
	{
		return false;
	}
	for (const FGameplayAbilitySpec& Spec : Theirs.GetActivatableAbilities())
	{
		const UCataclysmSkillTemplate* const Running = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (Running && Spec.IsActive()
			&& (Running->FreeRepeatCastBy.Get() == this
				|| (bOneForAll && Running->bFreeRepeat && !Skill.RowName.IsNone()
					&& Running->SkillRow == Skill.RowName)))
		{
			return false;
		}
	}
	return true;
}

FCataclysmWeaponSkill ACataclysmMinion::AsADeviceCasts(const FCataclysmWeaponSkill& Skill)
{
	FCataclysmWeaponSkill Copy = Skill;
	FCataclysmSkillShapeParams& Params = Copy.Params;
	if (UCataclysmWeaponSkills::DesignedSlotOf(Skill) != ECataclysmAbilitySlot::Ultimate)
	{
		// ECHO IS THE BURST OF ITS IMAGE, for nobody returns to it (2026-12-23).
		if (LeavesAnImage(Skill))
		{
			Copy.Shape = ECataclysmSkillShape::Strike;
			Params.MovementMode = ECataclysmMovementMode::Blink;
			Params.AngleDegrees = 360.0f;
			Params.RangeCm = 0.0f;
			Params.EffectDuration = 0.0f;
			Params.bBurstsAsAnImage = true;
		}
		return Copy;
	}
	const bool bRepeats = Params.Duration > 0.0f && Params.Interval > 0.0f;

	// A SPIN HOLDS NOBODY WHEN A DEVICE CASTS IT: the tag is what counts its user as channelling.
	if (Skill.Shape == ECataclysmSkillShape::Strike && bRepeats)
	{
		const FGameplayTag Channel = FGameplayTag::RequestGameplayTag(TEXT("Type.Channel"), /*ErrorIfNotFound=*/false);
		if (Channel.IsValid())
		{
			Copy.Tags.RemoveTag(Channel);
		}
		return Copy;
	}

	const bool bFlicker = Skill.Shape == ECataclysmSkillShape::Movement && bRepeats
		&& Params.MovementMode == ECataclysmMovementMode::Flicker;
	const bool bCharge = Skill.Shape == ECataclysmSkillShape::Movement
		&& Params.MovementMode == ECataclysmMovementMode::Charge;
	if ((!bFlicker && !bCharge) || Params.RangeCm <= 0.0f)
	{
		return Copy;
	}

	// NOBODY MOVES, SO WHAT PROTECTS THE MOVER GOES, and so does the time a death adds to a dance nobody dances.
	Copy.Shape = ECataclysmSkillShape::Strike;
	Params.MovementMode = ECataclysmMovementMode::Blink;
	Params.AngleDegrees = 360.0f;
	Params.bUntargetable = false;
	Params.Immune.Reset();
	Params.ScalingSource.Reset();
	Params.DurationPer = 0.0f;
	Params.MaxDuration = 0.0f;
	if (bFlicker)
	{
		Params.RadiusCm = Params.RangeCm;
		Params.MaxTargets = 1;
		Params.bStrikesOneInTurn = true;
		return Copy;
	}

	// ONE BLOW, SO NO SHARE OF A RUN LOWERS IT: the slot's own figure is written instead.
	Params.StrikeLineCm = Params.RangeCm;
	Params.Duration = 0.0f;
	Params.Interval = 0.0f;
	const float OneHit = UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(),
														  ECataclysmAbilitySlot::Ultimate).DamagePercent;
	if (OneHit > 0.0f && Copy.DamagePercent > OneHit)
	{
		Copy.DamagePercent = OneHit;
	}
	return Copy;
}

FCataclysmWeaponSkill ACataclysmMinion::AsThisGadgetCasts(const FCataclysmWeaponSkill& Held) const
{
	FCataclysmWeaponSkill Copy = AsADeviceCasts(Held);

	// RAISED BY "Gadgets have 20%-40% increased attack range", with this gadget's type tags, as `Spawn` raises a
	// type's reach; a multiplier of nought or less keeps the stated figure, as there. THE SKILL ITSELF IS LENGTHENED, so it
	// strikes as far as the gadget aims: until 2026-12-23 the row moved the choice of the enemy alone.
	const float Multiplier = UCataclysmCommand::SummonerMultiplierFor(Summoner, TEXT("minion_range"), TypeTags);
	if (Multiplier <= 0.0f)
	{
		return Copy;
	}
	FCataclysmSkillShapeParams& Params = Copy.Params;
	switch (Copy.Shape)
	{
	case ECataclysmSkillShape::Strike:
		(Params.StrikeLineCm > 0.0f ? Params.StrikeLineCm : Params.RadiusCm) *= Multiplier;
		break;
	case ECataclysmSkillShape::Projectile:
	case ECataclysmSkillShape::Debuff:
		Params.RangeCm *= Multiplier;
		break;
	default:
		break;
	}
	return Copy;
}

float ACataclysmMinion::SkillGadgetReachCm(const FCataclysmWeaponSkill& Held) const
{
	// THE SKILL'S OWN REACH (S4), and not the type row's: a Strike from the gadget lands only within its radius of the
	// gadget. WHAT SHORTENS IT FOR THE PLAYER IS COUNTED (2026-12-23) AND WHAT AN AREA ROW WIDENS IS NOT, so the gadget never
	// aims at an enemy its strike would reach only with a row it may lose.
	const float Reach = UCataclysmSkillTemplate::SurelyReachesCm(Summoner, AsThisGadgetCasts(Held));

	// AND AS FAR AS THE PLAYER'S ROW DRAGS THE ONE ENEMY OF THIS STRIKE FROM (Swallow, 2026-12-23), which the cast from here
	// looks for by the same row (`UCataclysmStrikeSkill::DragsItsTargetFromCm`), farther than the strike itself reaches.
	const UCataclysmAbilitySystemComponent* Theirs = Held.Shape == ECataclysmSkillShape::Strike && Held.Params.MaxTargets == 1
		? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner))
		: nullptr;
	const float DragsFromCm = Theirs
		? Theirs->StatForSkill(FName(UCataclysmStrikeSkill::StrikeDragsItsTargetFromMetresStat), Held.Tags, 0.0f) * 100.0f
		: 0.0f;
	return FMath::Max(Reach, DragsFromCm);
}

bool ACataclysmMinion::SkillGadgetReaches(const FCataclysmWeaponSkill& Held, const AActor* Enemy) const
{
	return IsValid(Enemy)
		&& FVector::Dist2D(GetActorLocation(), Enemy->GetActorLocation())
			<= SkillGadgetReachCm(Held) + ReachAllowanceCm + FCataclysmPlacedThingRoom::SolidRadiusToward(Enemy, GetActorLocation());
}

bool ACataclysmMinion::SkillGadgetMayCast(const FCataclysmWeaponSkill& Held)
{
	// AS A DEVICE CASTS IT, so an Ultimate that would hold or move its user is asked about in the form that does neither.
	FCataclysmWeaponSkill Skill = AsADeviceCasts(Held);

	// AND A `Requires` REFUSES NOTHING HERE SINCE 2026-12-23: a copy meets its condition round the place it is cast from
	// (`UCataclysmSkillTemplate::RequirementsAreMet`), and the skills that need the player somewhere are movement skills.
	Skill.Params.Requires.Reset();

	// THE SELF BUFF REFUSAL OF `RepeatsFromARow` IS WHAT IS LEFT OUT HERE, for this caller only (S13). It guards
	// against a second running copy of a self buff adding a second "more"; the player no longer casts the skill, and
	// `CastPlayersSkillFromHere` grants none while one this gadget granted still runs.
	return UCataclysmWeaponSkills::TemplateFor(Skill.Shape).Get() != nullptr
		&& UCataclysmDungeonModifierEffects::WildMagicLeavesOut(Skill) == ECataclysmWildMagicLeftOut::InThePool;
}

bool ACataclysmMinion::StepSkillGadget()
{
	if (!IsSkillGadget())
	{
		return false;
	}

	// A SKILL IT HOLDS AS AN AURA IS NOT CAST BY ITS CLOCK, and Touch Off's reach is drawn as an aura's is (2026-12-23).
	FCataclysmWeaponSkill Holds;
	const bool bHoldsASkill = SkillGadgetsSkill(Holds);
	if (Holds.RowName != AurasRow)
	{
		EndItsAura();
		AurasRow = Holds.RowName;
		UCataclysmMinionBodyComponent::Holds(*this, Holds);
	}
	if (bHoldsASkill && HeldAsAnAura(Holds))
	{
		return StepItsAura(Holds);
	}
	if (NeedsABurningEnemy(Holds) && AuraStands())
	{
		ShowAurasRing(Holds, SkillGadgetReachCm(Holds));
	}
	else
	{
		EndItsAura();
	}
	const float Age = GetGameTimeSinceCreation();

	// THE BASIC ATTACK'S GADGET KEEPS ITS BEAT (stack 2, P1), as the copy's clock does: the next cast is due one
	// interval after the last was due, and a mark more than one interval behind is brought to now, so the average
	// rate is the swing interval's and not the quarter-second step's. A step that casts nothing moves nothing, as the
	// keyed clock waits. AN INTERVAL OF NOUGHT OR LESS NEVER CASTS, the first cast included. The header says more.
	if (SkillGadgetSlot == ECataclysmAbilitySlot::BasicAttack)
	{
		FCataclysmWeaponSkill Basic;
		const float Interval = SkillGadgetsSkill(Basic) ? SkillGadgetSecondsBetweenCasts(Basic) : 0.0f;
		if (Interval <= 0.0f
			|| (bSkillGadgetHasCast
				&& Age - LastSkillGadgetCastAtAgeSeconds < Interval - SkillGadgetClockAllowanceSeconds)
			|| !CastPlayersSkillFromHere())
		{
			return false;
		}
		if (!bSkillGadgetHasCast)
		{
			bSkillGadgetHasCast = true;
			LastSkillGadgetCastAtAgeSeconds = Age;
			return true;
		}
		LastSkillGadgetCastAtAgeSeconds += Interval;
		if (Age - LastSkillGadgetCastAtAgeSeconds >= Interval)
		{
			LastSkillGadgetCastAtAgeSeconds = Age;
		}
		return true;
	}

	// AFTER THE FIRST CAST, NOTHING UNTIL ITS CLOCK HAS RUN, READ AGAIN EACH STEP, so a row put on or taken off, or a
	// change of weapon, moves the next cast. The header says why a step that casts nothing waits.
	if (bSkillGadgetHasCast)
	{
		FCataclysmWeaponSkill Skill;
		if (!SkillGadgetsSkill(Skill)
			|| Age - LastSkillGadgetCastAtAgeSeconds
				< SkillGadgetSecondsBetweenCasts(Skill) - SkillGadgetClockAllowanceSeconds)
		{
			return false;
		}
	}
	if (!CastPlayersSkillFromHere())
	{
		return false;
	}
	bSkillGadgetHasCast = true;
	LastSkillGadgetCastAtAgeSeconds = Age;
	return true;
}

bool ACataclysmMinion::CastPlayersSkillFromHere(bool bEvenForADeadPlayer, AActor* AimedAt, float ShotDamageMultiplier,
												const FCataclysmVolleyRecords* OfAVolley)
{
	// A SKILL GADGET, STANDING AND ABLE TO ACT, OF A PLAYER STILL HERE AND ALIVE. S11: the gadgets stay through the
	// player's death and cast nothing while it lasts; THE ONE CAST THE DEATH ITSELF MAKES is the exception (ruled
	// 2026-10-19, C2), and is let through only that refusal. See `FireForItsSummonersDeath`.
	AActor* const Player = Summoner.Get();
	// OR A SKILL GADGET'S SCRAP TRAP, which is a trap now and keeps the slot for its one cast (V5b1).
	const bool bScrapOfASkillGadget = bIsScrapTrap && SkillGadgetSlot != ECataclysmAbilitySlot::None;
	if (!(IsSkillGadget() || bScrapOfASkillGadget) || UCataclysmSkillEffects::IsDead(this)
		|| UCataclysmSkillEffects::CannotAct(this)
		|| !IsValid(Player) || (!bEvenForADeadPlayer && UCataclysmSkillEffects::IsDead(Player)))
	{
		return false;
	}

	// THE CAST ITSELF, FOR THIS GADGET'S SLOT, AT ITS OWN "MORE" AND A BOLTED GADGET'S (V5c).
	if (!CastSlotSkillFromHere(SkillGadgetSlot, bEvenForADeadPlayer, AimedAt,
							   ShotDamageMultiplier * BoltedMoreMultiplier(),
							   OfAVolley && OfAVolley->IsValidIndex(0) ? (*OfAVolley)[0] : nullptr))
	{
		return false;
	}
	++SkillGadgetCastsMade;
	UCataclysmMinionBodyComponent::Strikes(*this, LastSkillStartedAt.Get());
	// AND EVERY ATTACK IT HOLDS FROM BOLTING, AT THE ENEMY THE CAST AIMED AT (ruled BT3).
	FireBoltedAttacksAt(LastSkillStartedAt.Get(), OfAVolley);
	return true;
}

bool ACataclysmMinion::CastSlotSkillFromHere(ECataclysmAbilitySlot Slot, bool bEvenForADeadPlayer, AActor* AimedAt,
											 float ShotDamageMultiplier, const TSharedPtr<FCataclysmVolley>& OfAVolley)
{
	// NOT AT AN ENEMY AN EARLIER CAST OF ITS VOLLEY STRUCK, which it could not strike. 2026-12-21.
	if (OfAVolley.IsValid() && OfAVolley->HasStruck(AimedAt))
	{
		return false;
	}
	AActor* const Player = Summoner.Get();
	if (Slot == ECataclysmAbilitySlot::None || !IsValid(Player)
		|| (!bEvenForADeadPlayer && UCataclysmSkillEffects::IsDead(Player)))
	{
		return false;
	}

	// AND ONLY WHILE THE SLOT IS STILL CONVERTED. A judgement of the writing session: a player who takes the row off
	// casts the skill again with its key, and a gadget casting it as well would be the skill twice. The gadget stands
	// and casts nothing until the row is worn again; nothing destroys it, because nothing hears the gear change.
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (!Theirs || !Theirs->SlotIsASkillGadget(Slot))
	{
		return false;
	}

	// A SHAPELESS SKILL CASTS NOTHING (S10), nor one no row may cast again. See `SkillGadgetMayCast`. WHAT THE PLAYER'S
	// WEAPON SLOTS HOLD NOW for the slot, as `SkillGadgetsSkill` reads it for this gadget's own slot.
	const UCataclysmWeaponSlotsComponent* Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	const FCataclysmWeaponSkill* Held = Slots
		? Slots->GetAvailableSkills().FindByPredicate([Slot](const FCataclysmWeaponSkill& Each) { return Each.Slot == Slot; })
		: nullptr;
	if (!Held || !SkillGadgetMayCast(*Held))
	{
		return false;
	}
	const FCataclysmWeaponSkill& Skill = *Held;

	// NOR TOUCH OFF WHILE NOBODY IN ITS REACH BURNS (2026-12-23): it would refuse itself, and the cast waits ready instead.
	if (WaitsForAFire(Skill))
	{
		return false;
	}

	// NOT AT AN ENEMY BEYOND THE SKILL'S REACH (2026-12-23), NOR, FOR ONE THAT STRIKES ONE ENEMY IN TURN, AT ONE A WALL
	// HIDES, which it could not strike: the enemy its caller names may be another skill's, as a bolted gadget's is. It chooses
	// one it can strike instead, or in a volley leaves those to the volley's other casts. A scrap trap keeps the enemy that
	// set it off, as every trap does.
	if (IsValid(AimedAt) && !bIsScrapTrap
		&& (!SkillGadgetReaches(Skill, AimedAt)
			|| (AsADeviceCasts(Skill).Params.bStrikesOneInTurn
				&& !UCataclysmStrikeSkill::NoWallHides(AimedAt, GetActorLocation(), this, Player))))
	{
		if (OfAVolley.IsValid())
		{
			return false;
		}
		AimedAt = nullptr;
	}

	// THE PLAYER'S OWN ROW, WITH `Type.Deployable` ADDED TO ITS TAGS (S5), which `StampOnto` makes the one-use grant's
	// skill tags inside `Trigger`. AIMED BY THE SKILL'S OWN REACH (S4) AND STARTED FROM HERE by the part a Tyrant's
	// Minion shares, `StartPlayersSkillFromHere`, since Tyrant's Chains' ten-piece: the self buff's 8 m and its
	// running copy (S13), the highest-health row and the nearest enemy (S4, S9), and the free start (S1) are there.
	FCataclysmWeaponSkill AsTheGadgets = AsThisGadgetCasts(Skill);
	// A SCRAP TRAP'S STRIKE REACHES AS FAR AS ITS TRIGGER RADIUS, as every trap's does (2026-12-23).
	if (bIsScrapTrap)
	{
		ReachAtLeast(AsTheGadgets, ScrapTriggerRadiusCm);
	}
	AsTheGadgets.Tags.AddTag(DeployableTag());
	// AND `Type.Gadget` SINCE 2026-11-25, so a row meaning gadgets alone reaches the gadget's cast as a row naming
	// `Type.Deployable` does. A skill trap's cast carries neither (M5).
	if (TagOfAGadget().IsValid())
	{
		AsTheGadgets.Tags.AddTag(TagOfAGadget());
	}
	// AND `Type.Trap` FOR A SCRAP TRAP'S, which is a trap now, so the rows naming traps reach its cast as they reach a Bolt
	// Turret's scrap. It keeps the gadget's tags beside it, as that one does. Ruled by the coordinating session 2026-12-22.
	if (bIsScrapTrap && TagOfATrap().IsValid())
	{
		AsTheGadgets.Tags.AddTag(TagOfATrap());
	}
	// AND WHICH VOLLEY IT IS A CAST OF, FOR AS LONG AS IT STARTS: the use it begins asks (`CastOfAVolleyFor`). SET FOR EVERY
	// CAST, null for one of no volley, so a cast that a blow of a volley sets off is not counted among the volley's.
	TGuardValue<TSharedPtr<FCataclysmVolley>> Casting(CastsVolley, OfAVolley);

	// AND, FOR A SHOT A TRAP'S ROW ASKS (traps layer 6, J2, J3, J6), AT THE ENEMY IT NAMES AND AT ITS "MORE"; null and one
	// for the clock's own cast and the death's.
	return StartPlayersSkillFromHere(Player, AsTheGadgets, SkillGadgetReachCm(Skill), AimedAt, /*CastFromPlace=*/nullptr,
									 ShotDamageMultiplier);
}

int32 ACataclysmMinion::FireEveryGadgetAtTheDeathOf(AActor* Dying)
{
	// NOTHING FIRES WHILE THE DYING PLAYER'S ABILITY LIST IS LOCKED (#2472, ruled 2026-10-22): a death inside one of its
	// own activations would have every cast refused at `UCataclysmTriggeredSkill::Trigger`. The casts are kept, and the
	// end of that activation fires them by this same walk (`UCataclysmAbilitySystemComponent::DrainWaitingGadgetDeathCasts`).
	if (UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Dying)))
	{
		if (Theirs->KeepGadgetDeathCastsWhileLocked())
		{
			return 0;
		}
	}

	// THE LIST IS TAKEN ONCE, BEFORE THE FIRST GADGET FIRES, as a volley takes its list: every skill gadget standing as
	// the death is raised. A cast that somehow ended a later gadget leaves that one firing nothing (C3). SKILL GADGETS
	// ONLY: War's gadgets are not fired by this action, by the no-War mandate (ruled 2026-10-19, J2).
	TArray<ACataclysmMinion*> Standing;
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Dying))
	{
		ACataclysmMinion* AsGadget = Cast<ACataclysmMinion>(Follower);
		if (IsValid(AsGadget) && AsGadget->IsSkillGadget())
		{
			Standing.Add(AsGadget);
		}
	}
	int32 Fired = 0;
	for (ACataclysmMinion* Each : Standing)
	{
		if (IsValid(Each) && Each->FireForItsSummonersDeath())
		{
			++Fired;
		}
	}
	return Fired;
}

bool ACataclysmMinion::FireForItsSummonersDeath()
{
	// A SKILL GADGET ONLY (J2): any other gadget fires nothing.
	if (!IsSkillGadget() || UCataclysmSkillEffects::IsDead(this) || UCataclysmSkillEffects::CannotAct(this))
	{
		return false;
	}

	// IT CASTS ITS PLAYER'S SKILL ONCE BY ITS CLOCK'S OWN PATH (C2), THE CLOCK LEFT AS IT WAS (C4).
	if (!CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/true))
	{
		return false;
	}
	++SkillGadgetDeathCastsMade;
	return true;
}

void ACataclysmMinion::SkillGadgetClock(float& OutRemaining, float& OutDuration) const
{
	OutRemaining = 0.0f;
	OutDuration = 0.0f;
	FCataclysmWeaponSkill Skill;
	if (!IsSkillGadget() || !bSkillGadgetHasCast || !SkillGadgetsSkill(Skill))
	{
		return;
	}
	OutDuration = SkillGadgetSecondsBetweenCasts(Skill);
	OutRemaining =
		FMath::Max(0.0f, OutDuration - (GetGameTimeSinceCreation() - LastSkillGadgetCastAtAgeSeconds));
}

const ACataclysmMinion* ACataclysmMinion::SkillGadgetCasting(const UGameplayAbility* Skill)
{
	// THE ACTOR A FREE START WAS CAST BY, when that is a skill gadget. A copy is cast by a gadget too, and is not one.
	const UCataclysmSkillTemplate* Template = Cast<const UCataclysmSkillTemplate>(Skill);
	const ACataclysmMinion* Gadget = Template ? Cast<const ACataclysmMinion>(Template->FreeRepeatCastBy.Get()) : nullptr;
	return Gadget && Gadget->IsSkillGadget() ? Gadget : nullptr;
}

const ACataclysmMinion* ACataclysmMinion::SkillGadgetCasting(const FCataclysmHitDelivery& Delivery)
{
	// WHAT THE BLOW CARRIES FIRST, because a blow landing after its use has ended has no skill left to ask (stack 2,
	// item 3). A gadget's copy carries the copying gadget, which is no skill gadget, and is answered by the skill.
	const ACataclysmMinion* Carried = Cast<const ACataclysmMinion>(Delivery.CastBy.Get());
	return Carried && Carried->IsSkillGadget() ? Carried : SkillGadgetCasting(Delivery.Skill.Get());
}

const TCHAR* ACataclysmMinion::GadgetsTakeNoDamageStat = TEXT("gadgets_take_no_damage");
const TCHAR* ACataclysmMinion::GadgetHealthLostPercentPerSecondStat =
	TEXT("gadget_health_lost_percent_per_second");

bool ACataclysmMinion::StepNoDamageAndDrain()
{
	// THE WINDOW IS RENEWED ON EVERY STEP WHILE THE FLAG IS HELD, and left to lapse when it is not. `Spawn`
	// takes a gadget's first step as it places it, so the window is open from the first moment.
	if (AbilitySystemComponent && SummonersGadgetStat(GadgetsTakeNoDamageStat) > 0.0f)
	{
		AbilitySystemComponent->GrantDamageImmunity(NoDamageRenewalSeconds);
	}

	// AND THE DRAIN. The time since the last step is taken off the clock whether or not anything is owed for it,
	// so a gadget that comes to hold the row late is charged from then and not from its placing.
	const float Age = GetGameTimeSinceCreation();
	const float Elapsed = Age - LastDrainAtAgeSeconds;
	LastDrainAtAgeSeconds = Age;

	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	if (!AbilitySystemComponent || !AbilitySystemComponent->HasAttributeSetForAttribute(Health))
	{
		return true;
	}
	if (SpawnedMaxHealth <= 0.0f)
	{
		SpawnedMaxHealth =
			AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	}

	const float Percent = SummonersGadgetStat(GadgetHealthLostPercentPerSecondStat);
	if (Percent <= 0.0f || Elapsed <= 0.0f || SpawnedMaxHealth <= 0.0f)
	{
		return true;
	}

	const float Loss = SpawnedMaxHealth * Percent / 100.0f * Elapsed;
	const float Current = AbilitySystemComponent->GetNumericAttribute(Health);
	if (Current - Loss > SpawnedMaxHealth * DrainedToNothingShare)
	{
		// A DIRECT WRITE TO HEALTH, as the delayed share of damage taken is drained. It is not a blow, so the
		// no-damage window above does not meet it.
		AbilitySystemComponent->ApplyModToAttribute(Health, EGameplayModOp::Additive, -Loss);
		return true;
	}

	// AND THIS STEP TAKES THE LAST OF IT. Ruled 2026-10-13: a gadget the drain empties dies as destroyed.
	UE_LOG(LogCataclysm, Log,
		   TEXT("%s lost the last %.1f of its health to its summoner's drain and was destroyed."),
		   *GetName(), Current);

	// KILLED BY NOBODY, then health to nought and `HandleDeath`, the pair the delayed damage's drain uses. The
	// write reaches the death through the attribute hook, and `HandleDeath` refuses a second time.
	AbilitySystemComponent->RecordLastBlow(FCataclysmLastBlow());
	AbilitySystemComponent->SetNumericAttributeBase(Health, 0.0f);
	HandleDeath();
	return false;
}

float ACataclysmMinion::SecondsToRise(const FString& TypeName, bool bRaisedByARule)
{
	struct FRises
	{
		const TCHAR* Type;
		float Seconds;
		/** For one that a rule raised. */
		float Raised;
	};
	static constexpr FRises Known[] = {
		{TEXT("BarrowGuard"), 0.9f, 0.9f}, {TEXT("Husk"), 0.8f, 0.6f},		{TEXT("BoneReaper"), 1.2f, 1.2f},
		{TEXT("SkeletalMage"), 0.8f, 0.8f}, {TEXT("Ballista"), 0.44f, 0.44f}, {TEXT("BoltTurret"), 0.42f, 0.42f},
		{TEXT("Imp"), 0.9f, 0.6f},		   {TEXT("Effigy"), 0.8f, 0.6f},
	};
	for (const FRises& Each : Known)
	{
		if (TypeName == Each.Type)
		{
			return bRaisedByARule ? Each.Raised : Each.Seconds;
		}
	}
	return 0.0f;
}

bool ACataclysmMinion::IsStillRising() const
{
	const UWorld* const World = GetWorld();
	return World && World->GetTimeSeconds() < ActsFrom;
}

void ACataclysmMinion::StandsReady()
{
	const UWorld* const World = GetWorld();
	const float Left = World ? ActsFrom - World->GetTimeSeconds() : 0.0f;
	if (Left > 0.0f && GetLifeSpan() > Left)
	{
		SetLifeSpan(GetLifeSpan() - Left);
	}
	ActsFrom = 0.0f;
}

void ACataclysmMinion::WaitsForTheBlow(float Seconds)
{
	const UWorld* const World = GetWorld();
	if (!World || Seconds <= 0.0f)
	{
		return;
	}
	ActsFrom = FMath::Max(ActsFrom, static_cast<float>(World->GetTimeSeconds())) + Seconds;
	// ONE THAT STANDS FOR GOOD HAS NO SPAN TO LENGTHEN.
	if (GetLifeSpan() > 0.0f)
	{
		SetLifeSpan(GetLifeSpan() + Seconds);
	}
}

void ACataclysmMinion::HasRisen()
{
	const UWorld* const World = GetWorld();
	RisenAtSeconds = World ? World->GetTimeSeconds() : 0.0f;
	const float Sooner = SecondsToRise(TypeName) - SecondsToRise(TypeName, /*bRaisedByARule=*/true);
	if (Sooner > 0.0f && ActsFrom > 0.0f)
	{
		ActsFrom -= Sooner;
		if (GetLifeSpan() > Sooner)
		{
			SetLifeSpan(GetLifeSpan() - Sooner);
		}
	}
}

ACataclysmMinion* ACataclysmMinion::Spawn(AActor* InSummoner, const FVector& Location,
										  float Lifetime, bool bBurns,
										  const FString& InTypeName,
										  float HealthPercent)
{
	if (!IsValid(InSummoner) || Lifetime <= 0.0f)
	{
		return nullptr;
	}

	UWorld* World = InSummoner->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	// OWNED BY THE SUMMONER, and that is load-bearing rather than tidiness.
	// UCataclysmTeams::TeamOf follows the owner chain, so ownership is what
	// keeps a summon on its summoner's side on a client, where the team assigned
	// below is a server-side value that is not itself replicated.
	SpawnParams.Owner = InSummoner;
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// HALF A METRE FROM WHERE THE GROUND ENDS: its own width is known only once it is made.
	constexpr float GroundInsideCm = 50.0f;
	ACataclysmMinion* Minion = World->SpawnActor<ACataclysmMinion>(
		ACataclysmMinion::StaticClass(),
		// ON GROUND, WHATEVER IT IS: a summon, a trap or a gadget asked for over a town's depth stands on the nearest.
		UCataclysmMovement::NearestGround(World, Location, GroundInsideCm), FRotator::ZeroRotator, SpawnParams);
	if (!Minion)
	{
		return nullptr;
	}

	Minion->Summoner = InSummoner;
	Minion->bBurnsWhatItHits = bBurns;

	// Issue #1479: "the oldest" across every source of one kind. Game thread
	// only, like every spawn, so a plain counter is enough.
	static int64 NextSpawnOrder = 0;
	Minion->SpawnOrder = ++NextSpawnOrder;
	Minion->BodyNumber = Minion->SpawnOrder;

	// WHEN IT CAME UNDER COMMAND, for A Second Self's "held longest". Issue #1515.
	Minion->CommandedSinceSeconds = World->GetTimeSeconds();

	// ITS OWN NUMBERS, IF IT WAS TOLD WHAT IT IS. Before issue #622 every minion
	// carried one set of compile-time constants, so a ballista and an imp were
	// the same creature with a different name in the prose. A minion spawned
	// without a type keeps those defaults, which is what the tests that predate
	// this rely on.
	if (const FCataclysmMinionTypeRow* Type = FindType(LoadTypeTable(), InTypeName))
	{
		Minion->TypeName = InTypeName;
		Minion->bIsMachine = Type->Family.Equals(TEXT("Machine"), ESearchCase::IgnoreCase);

		// ITS TYPE ROW'S TAGS, which every summoner lookup below is asked with.
		// Issue #1833, deployable Part 1. Read by the same function its reserve
		// is asked with before the spawn, issue #2787.
		Minion->TypeTags = MinionTypeRowTags(*Type);
		// AND LENGTHENED BY THE SUMMONER'S `minion_range`, asked with this
		// minion's type tags so "Gadgets have 20%-40% increased attack range"
		// reaches a machine and not an imp. Issue #1833, ruled 2026-09-30.
		//
		// BOTH FIGURES, a judgement of that ruling: a minion finds what to attack
		// within its notice radius and strikes within its reach, so a gadget
		// whose reach alone grew would still fire only at what it noticed. The
		// two are equal on Bolt Turret and Ballista today.
		//
		// TAKEN HERE AND KEPT LIVE AFTER, by `UCataclysmNecromancerArmy::FiguresStep`
		// (the minions-update-live slice, step 3, 2026-12-20), and a multiplier of
		// nought or less keeps the stated figures, as duration's does.
		const float RangeMultiplier =
			UCataclysmCommand::SummonerMultiplierFor(InSummoner, TEXT("minion_range"), Minion->TypeTags);
		const float Lengthened = RangeMultiplier > 0.0f ? RangeMultiplier : 1.0f;
		Minion->ReachCm = Type->ReachCm * Lengthened;
		Minion->NoticeRadiusCm = Type->NoticeRadiusCm * Lengthened;
		Minion->AttackIntervalSeconds = Type->AttackIntervalSeconds;

		// AND WHETHER IT TAKES THE FURTHEST ENEMY WITHIN ITS REACH, which only the Ballista's row says. Issues #2397
		// and #1712. ANYTHING THAT IS NOT "Furthest", IN ANY CASE, IS NEAREST, an empty column included, so a value
		// the generator should have refused leaves the minion choosing as every minion did before the column was read.
		Minion->bTargetsTheFurthest = Type->TargetMode.Equals(TEXT("Furthest"), ESearchCase::IgnoreCase);

		// AND HOW FAST ITS SHOT FLIES AS A BOLT, nought for a blow that lands at once. Ballista's fan, 2026-12-10.
		Minion->BoltSpeedCmPerSecond = FMath::Max(0.0f, Type->BoltSpeedCmPerSecond);

		// AND WHETHER ANY CREATURE SEEKS IT AT ALL: not when its row states a threat of nought. The owner's decision of
		// 2026-11-01, issue #2553, "Nearest; threat 0 untargeted". NOUGHT OR LESS AND NOTHING ABOVE, so a turret at 5
		// is still sought by distance alone; `UCataclysmTargetCandidates::NearestHostile` is the reader.
		Minion->bDrawsNoAttention = Type->ThreatPercent <= 0.0f;

		// THE MOVE SPEED IS WRITTEN IN METRES PER SECOND and Unreal walks in
		// centimetres, the same conversion the shape parameters make.
		// A ZERO IS NOT A MISSING NUMBER HERE: it is what makes a turret, a
		// ballista and a spike trap stay where they are put, which is the whole
		// behavioural difference between the Summon shape and the Deployable
		// shape. Issue #621.
		Minion->bStaysWhereItIsPut = Type->MoveSpeed <= 0.0f;
		if (UCharacterMovementComponent* Movement = Minion->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = Type->MoveSpeed * 100.0f;
		}
		// AND KEPT, BECAUSE IT IS NO LONGER WHAT A MINION WITH A SUMMONER WALKS AT. Issue #2793: a walking minion takes
		// its summoner's pace (`RefreshWalkSpeed`); its type's speed is what it walks at with nobody to read, and its
		// being nought is still what marks a deployable.
		Minion->UncommandedWalkSpeedCmPerSecond = Type->MoveSpeed * 100.0f;

		// AND ITS OWN HEALTH AND DAMAGE, RAISED BY THE SUMMONER'S LEVEL. Issue
		// #340. The decision of 2026-08-06 reversed the rule this file used to
		// carry -- a minion deals its OWN damage, not a share of its summoner's
		// weapon -- and the four columns behind it have been in
		// `game/Data/MinionTypes.csv` since, read by nothing.
		//
		// THE LEVEL AT THE SUMMONING. A summoner who levels while it stands raises its blow and its health by the
		// difference: `UCataclysmNecromancerArmy::FiguresStep` and `HealthStep` (step 3, 2026-12-20).
		const int32 Level = LevelOfSummoner(InSummoner);
		Minion->OwnDamagePerHit =
			RaisedByLevel(Type->BaseDamage, Type->DamagePerLevel, Level);

		// AND WHAT ITS DEATH IS WORTH, AS A SHARE OF THAT BLOW. Issue #1515.
		// The type row states it, so an explosion is the minion's own figure
		// rather than the summoning skill's percentage of the summoner's
		// weapon. Only the radius still comes from the skill.
		Minion->ExplosionPercentOfOwnDamage = Type->ExplosionPercentOfOwnDamage;

		// MAXIMUM FIRST, THEN CURRENT, and the order is not incidental: the
		// vital attribute set clamps health to the maximum in
		// `PreAttributeChange`, so raising the current value first would clamp
		// it straight back down to the old maximum.
		// `ACataclysmEnemyCharacter` sets a creature's health the same way and
		// records the same reason.
		//
		// HEALTH IS TAKEN HERE AND KEPT LIVE AFTER, since the minions-update-live
		// slice, step 3 (2026-12-20): `UCataclysmNecromancerArmy::HealthStep`
		// re-reads it every quarter second, with the player's rule for a maximum
		// that moves. What follows is the history of why it was a snapshot.
		//
		// Issue #898. Damage is read fresh at every blow and attack speed at every
		// swing, so this was the one minion figure that did not follow a gear
		// change. It is a pool: the maximum is written to an attribute here and,
		// until step 3, nothing re-ran this when equipment or passives changed.
		//
		// AND THAT IS THE CASE THE DESIGN ALREADY NAMES. The decision of
		// 2026-09-13, section "Minions update live rather than snapshotting",
		// records the owner's ruling that minions should update "anytime
		// gear/passives/skills change", calls it "Not built, and not urgent by
		// the same ruling", and says where it bites: "A per-swing read is live
		// by construction, so this constrains health, which is set once at
		// spawn, and not a stat asked for at the moment of a blow."
		//
		// So damage and attack speed satisfy that ruling by the way they are
		// read, and this line is the one place it is outstanding. Deferred by
		// the ruling rather than missed.
		//
		// A MULTIPLIER OF ZERO LEAVES THE MINION ITS DEFAULT HEALTH rather than
		// being born dead, because the guard below already refuses a figure of
		// zero -- which it was written for a type row that states no health. No
		// shipped data reaches -100% minion health; this says what would happen
		// rather than adding a floor nobody chose.
		//
		// AND THE SHARE OF ITS TYPE'S HEALTH THE SKILL THAT DEPLOYED IT STATES, before anything else multiplies it: Iron
		// Fortress's 150 is its "50% increased HP" (issue #2927, 2026-12-21). Recorded first, because the live re-read
		// (`HealthStep`) asks the same function.
		Minion->DeployedHealthPercent = HealthPercent;
		const float OwnHealth =
			RaisedByLevel(Type->BaseHealth, Type->HealthPerLevel, Level) * Minion->DeployedHealthShare()
			* UCataclysmCommand::SummonerMultiplierFor(InSummoner, TEXT("minion_health"), Minion->TypeTags);
		if (Minion->AbilitySystemComponent && OwnHealth > 0.0f)
		{
			Minion->AbilitySystemComponent->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), OwnHealth);
			Minion->AbilitySystemComponent->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetHealthAttribute(), OwnHealth);
		}
		// AND WHAT IT FOLLOWS LIVE FROM, its row's figures and what it was given. Step 3, 2026-12-20.
		UCataclysmNecromancerArmy::RecordLiveFigures(
			Minion, *Type, Level, Minion->AbilitySystemComponent && OwnHealth > 0.0f ? OwnHealth : 0.0f, 0.0f);

		// AND A SHARE OF ITS SUMMONER'S SHIELD, FULL, IF THE SUMMONER HOLDS
		// SHARED BLOOD. Issue #1515. The step keeps it in line afterwards.
		UCataclysmRegeneration::SharedBloodStep(Minion, 0.0f, /*bFill=*/true);
	}
	else if (!InTypeName.IsEmpty())
	{
		// Named something the table does not have. Loud, because the generator
		// refuses an unknown name, so reaching here means the imported asset is
		// older than the sheet -- and the symptom is a ballista that behaves
		// like an imp, which nothing else would report.
		UE_LOG(LogCataclysm, Warning,
			TEXT("No minion type named '%s'. It was spawned carrying the "
				 "defaults instead. Run tools/generate_datatable_assets.py."),
			*InTypeName);
	}

	// The summoner's side, not one of its own. A Ritualist's imps must be
	// friendly to a second player in the party, not merely to the Ritualist,
	// and ownership alone cannot say that.
	Minion->SetGenericTeamId(UCataclysmTeams::TeamOf(InSummoner));

	// THE LIFETIME THE SKILL STATES, RAISED BY THE SUMMONER'S `minion_duration`.
	// Issue #1515: `Ritualist_basic_b_c0` Kept Longer, "+3% increased duration of
	// what you summon per point". Everything summoned comes through here, a
	// deployed machine as well as a summoned minion, and the stat belongs to the
	// summoner, so both are "what you summon".
	//
	// TAKEN HERE AND KEPT LIVE AFTER: `UCataclysmNecromancerArmy::FiguresStep`
	// scales the time it has LEFT by the new multiplier over this one (step 3,
	// 2026-12-20). A lifespan of nought, which never runs out, stays nought.
	//
	// A MULTIPLIER OF ZERO OR LESS KEEPS THE STATED LIFETIME, and this guard is
	// not the one health has for the same case. `SetLifeSpan(0)` means "never
	// expires", so a reduction of a hundred per cent would otherwise make a
	// minion permanent. No shipped row reduces the duration; this says what
	// would happen rather than leaving it to the engine's meaning of zero.
	const float DurationMultiplier =
		UCataclysmCommand::SummonerMultiplierFor(InSummoner, TEXT("minion_duration"), Minion->TypeTags);
	const float Duration = Lifetime * DurationMultiplier;
	// AND ITS TIME BEGINS WHEN IT HAS RISEN: see `SecondsToRise`.
	const float Rises = SecondsToRise(Minion->TypeName);
	Minion->ActsFrom = Rises > 0.0f ? World->GetTimeSeconds() + Rises : 0.0f;
	Minion->SetLifeSpan((Duration > 0.0f ? Duration : Lifetime) + Rises);
	// AND REMEMBERED, because it is what Rekindled gives again when the time runs out. The demonic tree rework of
	// 2026-11-24; see `LifeSpanExpired`.
	Minion->GrantedLifetimeSeconds = Duration > 0.0f ? Duration : Lifetime;
	// AND THE MULTIPLIER IT WAS GIVEN, which the live step measures a change against: one where the stated lifetime was
	// kept.
	if (UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Minion))
	{
		Mark->DurationMultiplier = Duration > 0.0f ? DurationMultiplier : 1.0f;
	}

	// AND A GADGET IS STOOD ON THE FLOOR UNDER WHERE IT WAS PUT, searched for from that height (C, accepted 2026-12-03).
	// A placing is held at the caster's height (`UCataclysmSkillTemplate::AimedPointWithin`), which is inside ground
	// raised more than about half a metre above the caster's feet. Nothing for a trap or a walking summon, which this ruling
	// does not reach, and nothing where no surface is found.
	StandGadgetOnTheFloor(Minion, Location.Z);

	// AND A GADGET TAKES ITS FIRST STEP AS IT IS PLACED. Ruled 2026-10-13. The step every character has comes up to
	// a quarter of a second after the spawn, and a gadget whose summoner's row says it takes no damage would take
	// damage until then. It does nothing for anything that is not a gadget, and at an age of nought the drain is
	// owed nothing and no volley's clock has come round; it is here for the window, and it records the maximum
	// health the gadget was placed with.
	GadgetStep(Minion);

	// AND A MINION THAT WALKS WALKS AT ITS SUMMONER'S PACE FROM ITS FIRST FRAME, and every frame after. Issue #2793.
	// Only such a minion ticks, and a device on its way: a deployable stays where it is put and has nothing to do per frame.
	Minion->TickWhileItMoves();
	Minion->RefreshWalkSpeed();

	// AND WHAT IT LOOKS LIKE, a machine turned as its summoner stands. No rule reads it.
	UCataclysmMinionBodyComponent::Give(*Minion, static_cast<float>(InSummoner->GetActorRotation().Yaw));

	return Minion;
}

void ACataclysmMinion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RefreshWalkSpeed();
	// AND ITS CHARGE, OR THE NEXT OF ITS PASSES, every frame: Barrow Guard's and Wailing Host's (2026-12-19).
	AdvanceMinionCharge(DeltaSeconds);
	// A WORN TRAP GOES WHERE ITS WEARER GOES, every frame, so it is drawn on the player and not a quarter second behind.
	KeepOnItsWearer();
	// AND A GADGET ON ITS WAY TO THE PLAYER, OR A TRAP ON ITS WAY TO AN ENEMY, which its step of a quarter of a second chose.
	// Until 2026-12-24 that step moved it too, more than a metre at once, four times a second.
	WalkAfterSummoner(DeltaSeconds);
	CreepTowardNearestEnemy(DeltaSeconds);
}

void ACataclysmMinion::TickWhileItMoves()
{
	SetActorTickEnabled(!StaysWhereItIsPut() || IsWorn() || bWalkingToRingPlace || CreepsTo.IsValid()
						|| CreepsToGround.IsSet());
}

void ACataclysmMinion::WearOn(AActor* Wearer, float RearmSeconds)
{
	if (!IsSkillTrap() || !IsValid(Wearer) || RearmSeconds <= 0.0f)
	{
		return;
	}
	WornBy = Wearer;
	WornRearmSeconds = RearmSeconds;
	WornHeightAboveWearerCm = static_cast<float>(GetActorLocation().Z - Wearer->GetActorLocation().Z);
	// ITS BODY NO LONGER BLOCKS A PAWN: it stands inside its wearer from now on, and a body that blocked would push the
	// player out of it on every step. The trap is set off by a search round it (`HostilesWithin`), not by being touched.
	if (UCapsuleComponent* Body = GetCapsuleComponent())
	{
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	// AND IT TICKS FROM NOW ON. `Spawn` switches the tick off for whatever stays where it is put, which a trap is, so until
	// 2026-12-23 a worn one moved only with its own step, four times a second, behind the player.
	SetActorTickEnabled(true);
	KeepOnItsWearer();
}

bool ACataclysmMinion::KeepOnItsWearer()
{
	if (!IsWorn() || IsActorBeingDestroyed())
	{
		return false;
	}
	// UNSEEN WITH ITS WEARER, whom Under Its Skin hides: what hangs at the hip belongs to the trap.
	SetActorHiddenInGame(WornBy->IsHidden());
	FVector At = WornBy->GetActorLocation();
	At.Z += WornHeightAboveWearerCm;
	if (GetActorLocation().Equals(At, 0.1f))
	{
		return false;
	}
	SetActorLocation(At, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	return true;
}

int32 ACataclysmMinion::TakeOffWornTrapsOf(const AActor* Player, ECataclysmAbilitySlot Slot)
{
	int32 TakenOff = 0;
	for (ACataclysmMinion* Each : SkillTrapsOf(Player))
	{
		if (Each && Each->IsWorn() && Each->SkillTrapSlot == Slot && !Each->IsActorBeingDestroyed())
		{
			Each->Destroy();
			++TakenOff;
		}
	}
	return TakenOff;
}

void ACataclysmMinion::RefreshWalkSpeed()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement || StaysWhereItIsPut())
	{
		return;
	}

	// ITS SUMMONER'S PACE, OR ITS OWN WHEN THERE IS NO SUMMONER TO READ. `CommandedWalkSpeedCmPerSecond` answers nought
	// for a summoner that is not a walking character, which no shipped summon has. Issue #2793.
	const float Commanded = UCataclysmCommand::CommandedWalkSpeedCmPerSecond(this);
	// AND FASTER WHILE AN AURA HOLDS THAT ON IT: War's Blood and Iron, "you and your allies within it ... move 15%
	// faster", 2026-11-25. A minion has no slow to drop for its immunity: nothing slows a minion's walk.
	const UCataclysmAbilitySystemComponent* Abilities =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(this));
	const float Raised =
		1.0f + (Abilities ? Abilities->AuraSharePercentNow(ECataclysmAuraShareKind::MovementRaised) : 0.0f) / 100.0f;
	const float Wanted = UCataclysmCommand::HeldToTheCommandersPace(
		this, (Commanded > 0.0f ? Commanded : UncommandedWalkSpeedCmPerSecond) * Raised);

	// ONLY ON A CHANGE, as a creature's walking speed is written: a state that changes rarely, not a value recomputed.
	if (!FMath::IsNearlyEqual(Movement->MaxWalkSpeed, Wanted))
	{
		Movement->MaxWalkSpeed = Wanted;
	}
}

float ACataclysmMinion::AttackReachCm() const
{
	return UCataclysmDetonation::AttackReachCmFor(this, ReachCm);
}

void ACataclysmMinion::AttackOnce()
{
	// Nearest first, one target. Used by tests and by anything that wants one
	// swing without a controller; the ordinary case is the controller calling
	// AttackTarget with what it chose.
	const TArray<AActor*> Nearby = UCataclysmTargeting::FindEnemiesInSphere(
		GetWorld(), this, GetActorLocation(), ReachCm, /*MaxTargets=*/1);
	if (Nearby.IsEmpty())
	{
		return;
	}

	AttackTarget(Nearby[0]);
}

void ACataclysmMinion::AttackTarget(AActor* Target)
{
	AttackTargetInAVolley(Target, /*OfAVolley=*/nullptr);
}

void ACataclysmMinion::AttackTargetInAVolley(AActor* Target, const FCataclysmVolleyRecords* OfAVolley)
{
	// FOUL WAKE'S DECOY ATTACKS NOTHING (DEM-WND-M-1, 2026-12-19): it stands and is attacked; its burst is its skill's.
	if (bIsFoulWakeDecoy)
	{
		return;
	}
	// A SCRAP TRAP DEALS NOTHING BUT ITS ONE SHOT (V5b1): its controller would otherwise swing it as the gadget it was.
	if (bIsScrapTrap && !bScrapTrapFiring)
	{
		return;
	}
	if (!IsValid(Summoner) || !IsValid(Target))
	{
		return;
	}
	// A LIVING BOMB'S ATTACK IS ITS DETONATION, when it has reached its enemy. The Second Rite's option 2, slice C of the
	// Death Cataclysm's finishing (2026-11-26): "Your minions run at the nearest enemy and detonate on contact". It is
	// destroyed by it, so nothing below runs.
	if (UCataclysmDetonation::DetonateOnContact(this, Target))
	{
		return;
	}
	// AND EVERY ATTACK A BOLTED GADGET HOLDS, AT THE SAME TARGET, after this blow (Bolted Together, V5c, ruled BT3). A
	// skill gadget fires its list from its cast instead, so its brain's swing does not fire it a second time.
	ON_SCOPE_EXIT
	{
		if (!IsSkillGadget())
		{
			FireBoltedAttacksAt(Target, OfAVolley);
		}
	};

	// EACH SWING IS AN ATTACK OF ITS OWN, so its first landed blow raises `first_hit_of_an_attack` for a commander whose
	// Conduit credits it: ruled by the coordinating session 2026-12-20. Taken by the commander's hit listener off this
	// minion's own ability system, so it never uses up the commander's attack. Nothing else reads it here.
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetAttacksFirstHitPending(true);
	}
	UCataclysmMinionBodyComponent::Strikes(*this, Target);
	DeliverBlowTo(Target, /*DamageFactor=*/1.0f);
}

void ACataclysmMinion::DeliverBlowTo(AActor* Target, float DamageFactor, const FCataclysmMinionBlowFigures* Carried)
{
	// ONE BLOW, PRICED AND LANDED, AND EVERYTHING A LANDED BLOW DOES. Split out of `AttackTarget` for Ballista's fan
	// (2026-12-10), so a machine's bolt lands the same blow a direct one does: `AttackTarget` calls this with a factor
	// of 1, and a bolt calls it on contact (`ACataclysmProjectile::HitOne`) with its own. Choosing the target, a scrap
	// trap's refusal, a living bomb's detonation and Bolted Together's attacks stay in `AttackTarget`, once a shot.
	if (!IsValid(Summoner) || !IsValid(Target))
	{
		return;
	}

	// ITS OWN DAMAGE, NOT A SHARE OF ITS SUMMONER'S WEAPON. Issue #340. This
	// file dealt 30% of the summoner's weapon until the decision of 2026-08-06
	// reversed that: "a minion reaches its summoner through three channels and
	// nothing else: its side, its base health and damage raised by the
	// summoner's level, and increased damage from one primary attribute
	// declared per minion type. **Everything else is blocked unless a modifier
	// names minions.**"
	//
	// THAT LAST SENTENCE USED TO BE MISSING FROM THIS COMMENT, and without it
	// the rule reads as forbidding minion gear. It does not: the same entry
	// summarises the owner's reversal in three parts, the third being "minion
	// affixes exist on gear on top of that", and it names an existing
	// minion-inheritance enchantment as a deliberate exception. A stat called
	// `minion_damage` is the case the qualifier is for. Issue #898.
	//
	// `ApplyDirectDamage` RATHER THAN `ApplyHit`, AND THAT IS THE WHOLE POINT.
	// `ApplyHit` computes weapon damage times a percentage and runs the
	// CASTER'S stat modifiers over it before handing the result to this same
	// function. Going through it would let EVERY increase the summoner carries
	// reach a minion's blow -- their increased attack damage, their increased
	// fire damage, all of it -- and that is the fourth channel the rule blocks.
	// The multiplier applied below is not: it comes from one stat that names
	// minions and nothing else.
	//
	// THE THIRD CHANNEL ARRIVES THROUGH THE SAME MULTIPLIER, SINCE ISSUE #340.
	// `game/Data/MinionScaling.csv` names one primary attribute per minion
	// type -- Spirit for a `Minion.Creature`, Agility for a `Minion.Machine`,
	// one percent a point -- and `UCataclysmPlayerClassStats::ApplyTo` records
	// each row as an increase on the summoner's `minion_damage` line requiring
	// the row's tag. Asking with this minion's own type tags, below, is what
	// lets Spirit reach an imp and not a ballista. In the increased bucket, so
	// it adds to gear's increased minion damage rather than multiplying it.
	// All three channels now work.
	//
	// IT IS NOT A PATH INVENTED FOR MINIONS. `ACataclysmGroundZone` uses the
	// same one in `ACataclysmGroundZone::Sweep` for a damaging area on the
	// floor: a zone deals the figure it was built with to everything standing
	// in it, and no stat of the caster's is read at the moment it ticks.
	// `CataclysmNova.cpp`, `CataclysmRetaliation.cpp`,
	// `CataclysmSkillTemplates.cpp` and `CataclysmEnemyModifiers.cpp` are the
	// other four callers.
	//
	// THE SUMMONER IS STILL THE INSTIGATOR. The Conduit keystone reads "damage
	// dealt by your minions counts as damage you dealt, for every effect of
	// yours that asks", and which side the blow belongs to is decided the same
	// way. Making the minion the instigator would be a smaller change to write
	// and would break both.
	//
	// THE DEFENDER'S MITIGATION STILL APPLIES. This is not
	// `ReduceHealthDirectly`, which bypasses every layer; evasion, block,
	// armour and resistance all run, and `Resolved` reports what they made of
	// it.
	//
	// A MINION WITH NO TYPE FALLS BACK TO THE OLD SHARE, AND THE GAME CAN
	// REACH THAT. `CataclysmSkillTemplates.cpp:3260` produces an empty type
	// name whenever a summoning skill's shape parameters name no minion
	// kind, and the deployable template at line 3022 passes its own name
	// through the same way. No shipped skill row leaves it empty today --
	// `test_every_demonic_minion_skill_produces_a_type_the_table_defines`
	// in `tools/tests/test_minion_stat_blocks.py` holds that -- so this is
	// what a mis-authored row degrades to, not a shape only tests reach.
	// Three tests older than the minion type table also summon one.
	FCataclysmDamageResult Resolved;
	float Dealt = 0.0f;
	// A WARHOUND'S BLOW IS A SHARE OF ITS SUMMONER'S ARMOUR, IN PLACE OF ITS TYPE'S OWN DAMAGE. Warlord's Will's
	// six-piece, ruled 2026-10-18 (Q5): "deals damage based on your armor", 20% a hit. Everything below that raises a
	// minion's blow raises it as it raises any other.
	// AND A SCRAP TRAP'S SHOT AT ITS MULTIPLIER, "at double damage" (V5b1).
	// AND A BOLTED GADGET'S "MORE", 10% FOR EACH GADGET IN IT (V5c).
	// THE FIGURES FIXED AT THE FIRING, CARRIED BY A BOLT, OR TAKEN NOW for a blow that lands at once. The branch below
	// tests the carried own blow, so a bolt fired under Bolted Together's guard is priced as it was fired.
	const FCataclysmMinionBlowFigures Figures = Carried ? *Carried : BlowFiguresNow();
	const float OwnBlow = Figures.OwnBlow;
	if (OwnBlow > 0.0f)
	{
		// PRICED NOW, AGAINST THE ENEMY STRUCK (`PriceBlowAgainst`), from the figures fixed at the firing (ruled by the
		// coordinating session 2026-12-10). AND THE FACTOR ITS CALLER GAVE IT: 1 for a direct blow and a main bolt, less
		// for an extra bolt of a fan.
		//
		// AND UNDER CONDUIT IT IS COUNTED BY THE COMMANDER'S ASHEN EDGE: "every third hit you land on a burning enemy
		// consumes its fire for 50% more damage" (DEM-SW-P-1, 2026-12-21). ASKED BEFORE THE BLOW and counted once it has
		// landed, before the fire this minion may light below, as `UCataclysmSkillEffects::ApplyHit` does for a
		// character's own. Null without Conduit.
		const TWeakObjectPtr<UCataclysmSelfBuffSkill> CountingTheBlow =
			UCataclysmSelfBuffSkill::CountingBurningHits(this, Target, /*Skill=*/nullptr);
		const bool bConsumesTheFire = CountingTheBlow.IsValid() && CountingTheBlow->NextBurningHitConsumes();
		bool bPricedCritical = false;
		const float Damage = FMath::Max(0.0f, DamageFactor) * PriceBlowAgainst(Target, Figures, &bPricedCritical)
			* (bConsumesTheFire ? CountingTheBlow->ConsumingHitMultiplier() : 1.0f);

		// THE MINION IS THE INSTIGATOR OF ITS OWN BLOW, SINCE ISSUE #1515. It
		// was the summoner until 2026-09-17, which is why everything read off
		// "the attacker" while a blow resolves had to be blocked by name. A
		// minion carries no combat attribute set and no weapon, so the same
		// readings now find nothing of its own rather than everything of its
		// summoner's, and a reading added later is blocked because it finds
		// nothing rather than because somebody remembered the list.
		//
		// AND A TRAP'S BLOW IGNORES THE SHARE OF ARMOUR ITS SUMMONER'S ROWS
		// NAMING `Type.Trap` STATE, AND NO OTHER. Ruled 2026-10-07, for "Your
		// traps ignore 20%-40% of enemy armor": a flat `armor_penetration`
		// row requiring `Type.Trap`. The design's rule is that a minion takes
		// nothing of its summoner's unless a modifier names it, and this
		// modifier names it. The same reader the gadget damage rows use above,
		// with a figure of nought, so the answer is those rows and nothing
		// else: not the summoner's attribute, and not a row with no tag.
		//
		// `bCannotPenetrate` STAYS SET AND MEANS WHAT IT MEANT. The figure
		// travels beside it, on the delivery, and is nought for a ballista, for
		// an imp, and for a trap whose summoner has no such row.
		//
		// A ROW NAMING `Type.Deployable` ON `armor_penetration` IS NOT READ.
		// The ruling names traps only, and no row is written that way today.
		FCataclysmHitDelivery BlowDelivery = MinionDelivery(this, /*bIsArea=*/false);
		// AND THE ROW OF THE SKILL THAT SUMMONED IT, WHICH WHAT THE BLOW TAKES FROM A CREATURE CREDITS. Issue #2764, slice
		// 2b: a minion a levelling skill made earns that skill experience, as a ground zone earns the skill that left it.
		// The struck creature's attribute set credits it, on a creature only. None for a minion no skill made.
		BlowDelivery.SkillRowToCredit = SummoningSkillRow;
		// AND AN EXTRA STRIKE SAYS IT IS ONE, as a character's does (`UCataclysmShadowImages::StrikeAgain`).
		if (bStrikingAgain)
		{
			BlowDelivery.bIsAnExtraStrike = true;
			BlowDelivery.bIsARowsAnswerToAnEvent = true;
		}
		// AND SO DOES A STRIKE AT AN ENEMY ITS SUMMONER HIT (Strength in Numbers, 2026-12-21).
		BlowDelivery.bIsAStrikeWithTheSummoner = bStrikingWithItsSummoner;
		// AND A MASTER'S EDGE CRITICAL STRIKE IS SAID TO BE ONE, at the multiplier already in `Damage`, so the defender
		// reports it critical and every on-critical effect hears it, and never rolls or multiplies it again. Ruled by the
		// coordinating session 2026-12-20: until then it was dealt larger and reported as a plain hit, Conduit or not.
		if (bPricedCritical)
		{
			BlowDelivery.PricedCriticalMultiplier = Figures.CritMultiplierPercent;
		}
		if (IsTrap())
		{
			if (const UCataclysmAbilitySystemComponent* NamingTraps =
					Cast<UCataclysmAbilitySystemComponent>(
						UCataclysmTargeting::AbilitySystemOf(Summoner)))
			{
				BlowDelivery.NamedArmorPenetrationPercent =
					NamingTraps->StatNamingTagAppliedTo(
						FName(TEXT("armor_penetration")), TagOfATrap(), /*Figure=*/0.0f,
						TypeTags, Target, GetGameTimeSinceCreation());
			}
		}
		const bool bDealt = UCataclysmSkillEffects::ApplyDirectDamage(
			this, Target, Damage,
			BlowDelivery, &Resolved);
		Dealt = Damage;
		if (bDealt && CountingTheBlow.IsValid() && !Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker)
		{
			CountingTheBlow->NoteBurningHitLanded(Target, Damage, bConsumesTheFire);
		}

		// EVERY MINION BLOW IS SAID, 2026-11-27: the owner's play log could not tell whether a minion swung at all,
		// since a creature's "HIT OUT" line does not name its attacker.
		UE_LOG(LogCataclysm, Display,
			   TEXT("MINION BLOW: %s (%s) struck %s: sent %.1f, landed %.1f, %.1f to health%s%s"),
			   *TypeName, *GetName(), *GetNameSafe(Target), Damage, Resolved.Landed(), Resolved.DealtToHealth,
			   Resolved.bEvaded ? TEXT(", evaded") : TEXT(""),
			   Resolved.bRefusedByImmunityToAttacker ? TEXT(", refused by immunity") : TEXT(""));
		// AND AN ORDERED ONE IS SEEN, once: not the same blow struck again.
		if (Resolved.Landed() > 0.0f && !bStrikingAgain)
		{
			ShowTheObeyedBlow(Target);
		}
		// AND THE SAME BLOW, ON A CREATURE, FOR THE FLOOR'S COMBAT SUMMARY (`CataclysmCombatSummary`), 2026-12-20.
		if (Cast<ACataclysmEnemyCharacter>(Target))
		{
			CataclysmCombatSummary::NoteBlow(this, /*bByMinion=*/true, Resolved.Landed(), Resolved.DealtToHealth);
		}
	}
	// AND NOTHING AT ALL WITHOUT A TYPE ROW, SINCE ISSUE #1515. A minion used
	// to fall back to 30% of its SUMMONER'S weapon damage here, which the
	// owner ruled a bug on 2026-09-17: a minion's blow carries the minion's
	// own numbers. `tools/generate_datatables.py` now refuses a summoning row
	// that names no minion type, so a minion with no stat block cannot be
	// summoned by shipped data at all, and one made any other way swings for
	// nothing rather than for its summoner.

	// AND THE BURN TAKES NONE OF THE SUMMONER'S DAMAGE OVER TIME STATS, for the
	// same reason its blow takes no critical strike, no penetration, no weapon
	// sub-type and no leech: it is applied with the summoner as the instigator,
	// and the design names damage over time among what a minion does not take
	// from its summoner. Issue #895.
	// A DESIGNED BURN, because `bBurnsWhatItHits` comes from the minion's own
	// row in the Minion Types sheet rather than from a chance on hit. Issue
	// #917: a designed ailment applies whether or not the blow hurt.
	//
	// AN EVADED SWING SETS NOTHING ALIGHT. Issue #1156, decided on 2026-09-04.
	// This one blow is evadable -- it is a single strike rather than area
	// damage, which the explosion below records -- so the test is worth making
	// here and would be worth nothing there.
	// A MACHINE'S BLOW IS ANNOUNCED TO ITS SUMMONER as `deployable_hit`, with
	// the machine's tags and the enemy struck, and landed only when it was not
	// evaded. Issue #1833, deployable Part 2: "Gadgets apply a 15%-25% armor
	// reduction to enemies they hit for 3 seconds" places a stack on that
	// enemy. A new event rather than `hit_dealt`, ruled 2026-09-25, because
	// `hit_dealt` carries unscoped rows that would begin firing on every
	// machine's blow.
	if (IsDeployable() && OwnDamagePerHit > 0.0f)
	{
		if (UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(
					UCataclysmTargeting::AbilitySystemOf(Summoner)))
		{
			// AND NOT LANDED WHEN THE ENEMY REFUSED IT AS IMMUNE TO ITS ATTACKER. Ruled
			// 2026-10-12. A machine's blow is refused that way only while its summoner
			// holds Conduit, which makes the blow the summoner's.
			Theirs->ActOnEvent(FName(TEXT("deployable_hit")), &TypeTags, 0.0f,
							   /*bLanded=*/!Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker,
							   Target);

			// AND THE SABOTEUR'S FERVOUR FOR A MACHINE'S LANDED BLOW, "one of them dealing damage": landed as the
			// event says it, so an evaded blow earns nothing. Slice C, 2026-11-24.
			if (!Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker)
			{
				FCataclysmWarFervour::GainOnDeviceHit(Theirs, TypeTags);
				// AND ITS PLAYER STRIKES WITH IT, for the Army of One (2026-12-21). A gadget's alone: a spike trap is none.
				StrikeWithItsPlayer(Resolved.Struck);
			}
		}
	}
	// ANY OTHER MINION'S BLOW IS ANNOUNCED TO ITS SUMMONER as `minion_hit`, ONCE, with the minion's tags and the enemy
	// struck, landed only when it was not evaded and not refused as immune to its attacker: Cold Hands and Grave Cold,
	// the Death trees' slice C6d1 (2026-11-25), as ruled. Once per landed blow whatever Conduit does with `hit_dealt`.
	else if (OwnDamagePerHit > 0.0f)
	{
		if (UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner)))
		{
			// WITH WHAT REACHED THE ENEMY'S HEALTH AS ITS AMOUNT, so an ailment a row applies on it meets the owner's
			// ailment rule as a hit's does (a tenth of the target's maximum health from 2026-09-02, #917, until the
			// ruling of 2026-11-26; more than nought dealt since, and health reached for a bleed). Window death3-w2 found
			// it carried nought, which refused every ailment: Cold Hands' and Grave Cold's Necrosis never landed.
			// AND EVERYTHING IT LANDED, its shield's part included, which an ailment a row lays asks above nought since the
			// owner's ruling of 2026-11-26.
			const float WasLanded = Theirs->SetHitBeingAnnouncedLanded(Resolved.Landed());
			Theirs->ActOnEvent(FName(TEXT("minion_hit")), &TypeTags, Resolved.DealtToHealth,
							   /*bLanded=*/!Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker, Target);
			Theirs->SetHitBeingAnnouncedLanded(WasLanded);
		}
	}

	if (bBurnsWhatItHits && !Resolved.bEvaded)
	{
		// THE MINION SETS THE FIRE, AS IT DEALT THE BLOW. Ruled on 2026-09-17
		// under the project owner's delegation, with the instigator change
		// above: a burn a minion's swing applies is the minion's, or a minion's
		// swing and the fire it starts would belong to different characters.
		//
		// AND IT CREDITS THE SKILL THAT SUMMONED THE MINION, its ticks crediting the row as the blow did (issue #2764,
		// slice 2b), AND IS SIZED BY THAT SKILL'S LEVEL, ON A CREATURE, ONCE. Issue #2784, ruled 2026-11-22 (Q4) from the
		// owner's answer of 2026-11-19, "Yes, they scale too". THIS SAID THE BURN WAS "a share of the blow just dealt,
		// which already carries the level factor", and passed none: a burn is flat (`DoT_Burn`, 25 a second), not a share
		// of the blow, so Summon Imp's imps never burned harder as it levelled. The factor is the one the swing took.
		UCataclysmSkillEffects::ApplyBurn(this, Target, Dealt,
										  /*bScalesWithInstigator=*/false,
										  /*bBurnIsDesigned=*/true, /*DealtBy=*/this, /*Skill=*/nullptr,
										  /*SkillTagsWithNoSkill=*/nullptr, /*SkillRowWithNoSkill=*/SummoningSkillRow,
										  /*LevelFactor=*/Cast<const ACataclysmEnemyCharacter>(Target)
											  ? LevelFactorOnCreatures : 1.0f);
	}

	// AND A WARHOUND'S HIT TAUNTS THE ENEMY STRUCK, for its summoner's row's seconds. Warlord's Will's six-piece, ruled
	// 2026-10-17 (#6) and 2026-10-18 (Q1, Q2); what a taunt is, and what refuses it, is `UCataclysmTaunt`'s. A HIT, as
	// the burn above is: a blow that was dealt and not evaded, and not one the enemy refused as immune to its attacker.
	if (bIsWarhound && Dealt > 0.0f && !Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker)
	{
		UCataclysmTaunt::ApplyTaunt(this, Target, SummonerStat(Summoner, WarhoundTauntSecondsStat));
	}

	// AND THE EFFECT ITS SUMMONING ROW GAVE ITS BLOWS, on a blow that landed. Issue #2885, the Death draft's N11: Bone
	// Choir's mages, "every bolt they throw Cripple what they hit". As the burn above: not an evaded blow, and, as the
	// Warhound's taunt, not one the enemy refused as immune to its attacker. Nothing for a minion its row taught none.
	if (!EffectTagsItsBlowsLay.IsEmpty() && !Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker)
	{
		LayTheEffectsItsBlowsLay(Target);
	}

	// AND THE PIN IT WAS TAUGHT, on the same blows: Ballista's bolts (2026-12-23).
	if (PinSecondsItsBlowsLay > 0.0f && !Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker)
	{
		UCataclysmSkillEffects::ApplyPin(this, Target, PinSecondsItsBlowsLay);
	}

	// AND IT IS SEEN ON THE ONE STRUCK, for a machine whose skill shows that (Ballista, Iron Fortress). A picture only.
	if (!Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker)
	{
		UCataclysmMinionBodyComponent::BlowLanded(*this, *Target);
	}

	// AND THE DAMAGE OVER TIME IT WAS TAUGHT, on a blow that landed and on a target still alive. The Bolt Turret's Bleed,
	// the Saboteur rework's slice (a), 2026-12-02. AS THE IMP'S BURN ABOVE, a judgement of that slice: the table's figure,
	// not scaled by this minion (`bScalesWithInstigator` false), sized on a creature by the skill's level at the making,
	// dealt by this minion and crediting the row that made it. A SECOND BLOW's bleed goes through `ApplyDamageOverTime`'s
	// rule, unchanged here: the strongest wins, and an equal or weaker one refreshes how long the running one lasts.
	//
	// AN AILMENT PASSES THE SAME TWO CHECKS A PLAYER'S BLOW ASKS OF IT (`UCataclysmAilments::RollOnLandedBlow`), issue
	// #3072: the blow landed something on a target still alive (`BlowCanCarryAnAilment`), and a bleed only from a blow
	// that reached health (`BlowCanCarryABleed`), "bleed should be the only ailment that doesn't apply against energy
	// shield" (the owner, 2026-11-26). THE PREDICATES AND NOT `UCataclysmAilments::Apply`, which would size the bleed by
	// the applier's stats; this keeps the minion's own figure. A damage over time that is not an ailment is not asked.
	if (!DamageOverTimeTagsItsBlowsLay.IsEmpty() && !Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker
		&& !UCataclysmSkillEffects::IsDead(Target))
	{
		const float OnThisTarget = Cast<const ACataclysmEnemyCharacter>(Target) ? LevelFactorOnCreatures : 1.0f;
		for (const FGameplayTag& DamageOverTimeTag : DamageOverTimeTagsItsBlowsLay)
		{
			const FCataclysmAilmentKind* Ailment = UCataclysmAilments::KindWithTag(DamageOverTimeTag);
			if (Ailment
				&& (!UCataclysmAilments::BlowCanCarryAnAilment(Target, Resolved.Landed())
					|| (UCataclysmAilments::IsBleed(*Ailment)
						&& !UCataclysmAilments::BlowCanCarryABleed(Target, Resolved.DealtToHealth))))
			{
				continue;
			}
			const FCataclysmStatusEffectNumbers Numbers = UCataclysmSkillEffects::NumbersForEffectTag(DamageOverTimeTag);
			if (Numbers.bUsable)
			{
				UCataclysmSkillEffects::ApplyDamageOverTime(
					this, Target, Numbers.DamagePerTickAgainst(Dealt) * FMath::Max(0.0f, OnThisTarget),
					Numbers.DurationSeconds, DamageOverTimeTag, /*bScalesWithInstigator=*/false, /*DealtBy=*/this,
					/*Skill=*/nullptr, /*DamageType=*/NAME_None, /*bIsConvertedDamage=*/false,
					/*SkillTagsWithNoSkill=*/nullptr, /*SkillRowWithNoSkill=*/SummoningSkillRow);
			}
		}
	}

	// AND THE MINION'S OWN CHANCES TO APPLY AN AILMENT, rolled on a blow that landed. Issue #3098, Part 6, ruled
	// 2026-12-06: the summoner's `minion_<ailment>_chance` stats, asked with this minion's tags
	// (`UCataclysmAilments::MinionChancesFor`), and WITHOUT CONDUIT never the summoner's own chances, which this blow
	// still does not carry (`bCarriesNoAilmentChance`, #899); under Conduit they join this roll (ruled 2026-12-20). THROUGH THE ROLL A PLAYER'S BLOW TAKES (`RollChancesOn`), so the owner's
	// rules hold as they hold there: the blow must have landed more than nought on a target still alive (asked here, as
	// `RollOnLandedBlow` asks it), a bleed only from a blow that reached health, and a chance above 100% becomes
	// magnitude. THE MINION APPLIES WHAT LANDS, PRICED AS ITS IMP'S BURN IS (`FCataclysmLaidByAMinion`). Not an evaded
	// blow and not one refused as immune to its attacker, as the effects above. A machine's blow too: every minion type
	// carries `Type.Minion`, and a row scopes to `Minion.Machine` or `Minion.Creature` by the tags.
	// AND WHAT A SKILL SET ON THE TARGET (Hemlock, DTH-FST-P-3): "every blow that lands on it, from you, your minions or
	// your allies, rolls 100% Poison chance on it". Here and not in `RollOnLandedBlow` for a minion's blow, so it is
	// priced as the minion's own chances are and rolled once. AND UNDER CONDUIT THE SUMMONER'S OWN CHANCES TOO, in the
	// same roll, priced as the summoner's (`UCataclysmAilments::RollForAFollowersBlow`, ruled 2026-12-20).
	if (OwnDamagePerHit > 0.0f)
	{
		UCataclysmAilments::RollForAFollowersBlow(
			this, Target, Resolved.Landed(), Resolved.DealtToHealth, Resolved.bWasCritical,
			Resolved.bEvaded || Resolved.bRefusedByImmunityToAttacker, Summoner.Get(), TypeTags, /*bArea=*/false,
			Cast<const ACataclysmEnemyCharacter>(Target) ? LevelFactorOnCreatures : 1.0f, SummoningSkillRow,
			/*bAddChancesSetOnTheDefender=*/true, /*bOnlyUnderConduit=*/false);
	}

	// AND UNDER CONDUIT, WHAT A HIT OF THE COMMANDER'S DOES ONCE IT HAS LANDED: the crows, the chain and the extra strikes
	// (`UCataclysmSkillEffects::SetOffTheCommandersOnHitEffects`). An extra strike is this blow again, whole, marked one.
	// A blow that landed: not evaded, not refused as immune to its attacker. Nothing without Conduit.
	if (OwnBlow > 0.0f && !Resolved.bEvaded && !Resolved.bRefusedByImmunityToAttacker)
	{
		FCataclysmHitDelivery Blow;
		Blow.bIsAnExtraStrike = bStrikingAgain;
		Blow.bIsAStrikeWithTheSummoner = bStrikingWithItsSummoner;
		UCataclysmSkillEffects::SetOffTheCommandersOnHitEffects(this, Target, Blow, Dealt, Resolved.bWasCritical, [&]()
		{
			TGuardValue<bool> Again(bStrikingAgain, true);
			DeliverBlowTo(Target, DamageFactor, &Figures);
		});
	}

	if (!bStrikingAgain)
	{
		++AttacksMade;
	}

	// AND A GADGET WHOSE BLOW KILLED FIRES A BURST, WHERE ITS SUMMONER'S ROW SAYS SO. Ruled 2026-10-13 by the
	// coordinating session under the owner's delegation, for "When a gadget kills an enemy, it fires an additional
	// burst at the nearest enemy within its range". One ordinary blow, at once, at the nearest enemy within its
	// reach, or nothing if there is none.
	//
	// WHETHER THIS BLOW KILLED IS READ OFF THE ENEMY AND NOT OFF THE DEATH'S ANNOUNCEMENT. The blow reached health
	// (`Resolved` is what the enemy made of it; a blow on a body reaches nothing), the enemy is dead now, and the
	// record of the last blow on it, which is what a death names its killer from, says this gadget dealt it and
	// that it was not a tick. So a kill made inside this call by something else does not count: a row of the
	// summoner's that the `deployable_hit` above fired is dealt by the summoner, and a tick of a burn set above is
	// a tick. Under Conduit the record's attacker is the summoner and what dealt it is still this gadget, so the
	// kill counts.
	//
	// LAST IN THIS FUNCTION, so the death has been announced to every listener and the dead enemy's own
	// `HandleDeath` has finished before the burst strikes anybody. A listener to the death that struck from inside
	// it is what `UCataclysmCombatEvents::AfterThisDeathIsHeard` exists to order; this needs none of it.
	//
	// IT CALLS THIS FUNCTION AGAIN, so a kill by a burst fires another, as ruled. HOW DEEP IT CAN GO: one call for
	// each kill in a row, and each needs a living enemy within reach that the burst then kills. The search leaves
	// out the dead, so no enemy is struck by two bursts of one chain, and the chain is no longer than the number
	// of enemies standing within reach when it began. It stops at the first burst that does not kill, or that
	// finds nobody. A gadget that died in its own blow, to the retaliation it provoked, fires nothing.
	if (Resolved.DealtToHealth > 0.0f && UCataclysmSkillEffects::IsDead(Target)
		&& !UCataclysmSkillEffects::IsDead(this))
	{
		const UCataclysmAbilitySystemComponent* Killed =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target));
		const bool bOwnBlowKilled = Killed && Killed->GetLastBlow().IsOnRecord()
			&& Killed->GetLastBlow().DealtBy.Get() == this && !Killed->GetLastBlow().bDamageOverTime;
		if (bOwnBlowKilled && SummonersGadgetStat(GadgetsBurstOnKillStat) > 0.0f)
		{
			const TArray<AActor*> WithinReach = HostilesWithinReach();
			if (!WithinReach.IsEmpty())
			{
				++BurstsFired;
				// AN ORDINARY BLOW, whatever a row asked of the one that killed.
				TGuardValue<float> Ordinary(AskedShotMultiplier, 1.0f);
				AttackTarget(WithinReach[0]);
			}
		}
	}
}

const TCHAR* ACataclysmMinion::MachineExtraBoltsStat = TEXT("machine_extra_bolts");
const TCHAR* ACataclysmMinion::MachineExtraBoltLessPercentStat = TEXT("machine_extra_bolt_less_percent");
const TCHAR* ACataclysmMinion::MachineEveryBoltLessPercentStat = TEXT("machine_every_bolt_less_percent");

const TCHAR* ACataclysmMinion::DeployableShootsWeaponPercentStat = TEXT("deployable_shoots_weapon_percent");

float ACataclysmMinion::ShootsWeaponPercent() const
{
	if (!IsValid(Summoner))
	{
		return 0.0f;
	}
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	// ASKED WITH THIS MACHINE'S TYPE TAGS AND ITS PLACING SKILL'S ROW TAGS, as Ballista's fan is, so a row requiring
	// `Item.Weapon.Crossbow, Element.Death, Slot.Special` reaches the Effigy and nothing else.
	return Theirs
		? FMath::Max(0.0f, Theirs->StatForSkill(FName(DeployableShootsWeaponPercentStat), TypeAndPlacingSkillTags(), 0.0f))
		: 0.0f;
}

float ACataclysmMinion::WeaponBoltReachCm() const
{
	return PlacingSkillRangeCm > 0.0f ? PlacingSkillRangeCm : ReachCm;
}

ACataclysmProjectile* ACataclysmMinion::LooseAWeaponBoltAt(AActor* Target, float Percent)
{
	if (Percent <= 0.0f || !IsValid(Summoner) || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target))
	{
		return nullptr;
	}
	const FVector From = GetActorLocation();
	FVector Along = Target->GetActorLocation() - From;
	Along.Z = 0.0f;
	const float DistanceCm = Along.Size();
	const FVector Toward = Along.GetSafeNormal();
	if (Toward.IsNearlyZero() || DistanceCm > WeaponBoltReachCm())
	{
		return nullptr;
	}
	// THE SUMMONER'S SHOT, FIRED FROM HERE: priced as `Percent` of the summoner's weapon damage, with the placing skill's
	// row tags, and that skill as its firing skill while it is known. Never joined to a use: each bolt is fired alone.
	ACataclysmProjectile* Bolt = ACataclysmProjectile::Fire(
		Summoner, From, From + Toward * (DistanceCm + WeaponBoltReachPastCm), ACataclysmProjectile::DefaultBodyRadiusCm,
		WeaponBoltSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false, Percent, SummoningSkillTags,
		/*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f,
		/*InSkillHealthCostPercent=*/-1.0f, PlacedBySkill.Get());
	if (!Bolt)
	{
		return nullptr;
	}
	// THAT ENEMY AND NO OTHER, turning toward it as it flies; a bolt that never touches it strikes nobody.
	Bolt->StrikeOnly(Target);
	Bolt->bDetonatesWhenItStops = false;
	// THE SUMMONER FIRES IT, SO `Fire` COULD NOT TELL IT FOR A GADGET'S SHOT (Combat Engineer, 2026-12-21).
	Bolt->bPassesThroughWalls = ShotsPassThroughWalls();
	WeaponBoltsLoosed.Add(Bolt);
	UE_LOG(LogCataclysm, Verbose, TEXT("MACHINE WEAPON BOLT: %s (%s) loosed a bolt at %s for %.1f%% weapon damage"),
		   *TypeName, *GetName(), *GetNameSafe(Target), Percent);
	return Bolt;
}

void ACataclysmMinion::AttackChosenByItsBrain(AActor* Target)
{
	// NOTHING WHILE IT CHARGES, AND NOTHING FROM ITS BRAIN AT ALL WHILE IT MAKES PASSES: the charge's meeting is its
	// attack (Barrow Guard's and Wailing Host's skill enchantments, DTH-GS-U-4 and DTH-GS-S-5, 2026-12-19).
	if (bMinionCharging || bMakesPasses)
	{
		return;
	}

	// AND A BOLT OF THE SUMMONER'S, WHEN A ROW SAYS SO, with every attack its brain chooses, before the attack itself,
	// which is unchanged (Effigy's skill enchantment, DTH-XB-S-2, 2026-12-18). See `DeployableShootsWeaponPercentStat`.
	if (const float Percent = ShootsWeaponPercent(); Percent > 0.0f)
	{
		LooseAWeaponBoltAt(Target, Percent);
	}

	// A BLOW AT ONCE FOR EVERY MINION BUT ONE THAT FIRES ITS SHOT AS A BOLT, and for that minion too wherever its shot
	// could not be a bolt: a scrap trap's one shot, a skill gadget's cast, a living bomb's contact. Ruled by the
	// coordinating session 2026-12-10: only this attack fires a bolt. ANY MINION WITH A BOLT SPEED, machine or creature:
	// the Skeletal Mage's 1400 cm/s since 2026-12-16, and the generator has refused no family since.
	if (BoltSpeedCmPerSecond <= 0.0f || bIsScrapTrap || IsSkillGadget() || UCataclysmDetonation::IsALivingBomb(this)
		|| !IsValid(Summoner) || !IsValid(Target))
	{
		AttackTarget(Target);
		return;
	}
	FireShotOfBolts(Target, ExtraBoltsOfAShot());
}

TArray<FCataclysmMachineExtraBolt> ACataclysmMinion::ExtraBoltsOfAShot() const
{
	TArray<FCataclysmMachineExtraBolt> Extra;
	if (BoltSpeedCmPerSecond <= 0.0f || !IsValid(Summoner))
	{
		return Extra;
	}
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	if (!Theirs)
	{
		return Extra;
	}
	// THE FAN'S SOURCE (WAR-SPR-S-1): asked with this machine's type tags AND its placing skill's row tags, so a row
	// requiring `Item.Weapon.Spear, Element.War, Slot.Special` reaches Ballista's ballista and not Iron Fortress's. A
	// WHOLE NUMBER OF BOLTS, rounded; the generator refuses a row stating a fraction of one.
	const FGameplayTagContainer Asking = TypeAndPlacingSkillTags();
	const int32 Bolts = FMath::Max(0, FMath::RoundToInt(Theirs->StatForSkill(FName(MachineExtraBoltsStat), Asking, 0.0f)));
	const float LessPercent =
		FMath::Clamp(Theirs->StatForSkill(FName(MachineExtraBoltLessPercentStat), Asking, 0.0f), 0.0f, 100.0f);
	for (int32 Index = 0; Index < Bolts; ++Index)
	{
		FCataclysmMachineExtraBolt Bolt;
		Bolt.DamageFactor = 1.0f - LessPercent / 100.0f;
		Extra.Add(Bolt);
	}

	// AND `projectile_count`'S, ONE MORE BOLT FOR EACH, AT THE WHOLE BLOW, as a projectile skill's extra shots deal the whole
	// of theirs (issue #3267; the owner, 2026-12-10, chose "Add machine bolts"). ONLY FOR A MACHINE WHOSE PLACING SKILL IS
	// TAGGED `Type.Projectile`, Ballista and Bolt Turret: asked here, and not left to the row, because Soul Collector's
	// capstone row requires no tag and would otherwise reach Iron Fortress's ballistas and a Skeletal Mage. Rounded and
	// never below nought, as `UCataclysmProjectileSkill::ExtraProjectilesWithRows` reads it.
	const FGameplayTag Projectile = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Projectile")), /*ErrorIfNotFound=*/false);
	if (Projectile.IsValid() && Asking.HasTag(Projectile))
	{
		const float Added = Theirs->StatForSkill(FName(UCataclysmProjectileSkill::ProjectileCountStat), Asking, 0.0f);
		Extra.AddDefaulted(FMath::Max(0, FMath::RoundToInt(Added)));
	}
	return Extra;
}

float ACataclysmMinion::EveryBoltDamageFactor() const
{
	if (!IsValid(Summoner))
	{
		return 1.0f;
	}
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	if (!Theirs)
	{
		return 1.0f;
	}
	// THE BOLT TURRET'S FAN (WAR-XB-S-1), asked with the same tags as the fan's count, so a row requiring
	// `Item.Weapon.Crossbow, Element.War, Slot.Special` reaches the Bolt Turret's shot and not a ballista's.
	const float LessPercent = FMath::Clamp(
		Theirs->StatForSkill(FName(MachineEveryBoltLessPercentStat), TypeAndPlacingSkillTags(), 0.0f), 0.0f, 100.0f);
	return 1.0f - LessPercent / 100.0f;
}

float ACataclysmMinion::ExtraBoltDegrees(int32 Index)
{
	const int32 Pair = FMath::Max(0, Index) / 2 + 1;
	const float Side = (Index % 2 == 0) ? -1.0f : 1.0f;
	return Side * static_cast<float>(Pair) * UCataclysmProjectileSkill::FanDegreesBetweenProjectiles;
}

int32 ACataclysmMinion::FireShotOfBolts(AActor* Target, const TArray<FCataclysmMachineExtraBolt>& Extra)
{
	BoltsOfTheLastShot.Reset();
	if (!IsValid(Summoner) || !IsValid(Target) || BoltSpeedCmPerSecond <= 0.0f)
	{
		return 0;
	}
	// A SHOT IS ONE ATTACK, its first bolt to land its first hit, as `AttackTarget`'s swing is (2026-12-20).
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetAttacksFirstHitPending(true);
	}
	UCataclysmMinionBodyComponent::Strikes(*this, Target);

	// AND BOLTED TOGETHER'S ATTACKS, ONCE A SHOT, AT THE SAME TARGET, after the bolts leave (the plan's J5): each is a
	// blow that lands at once, as `AttackTarget` fires them.
	ON_SCOPE_EXIT
	{
		if (!IsSkillGadget())
		{
			FireBoltedAttacksAt(Target);
		}
	};

	// THE FIGURES FIXED NOW, AND CARRIED BY EVERY BOLT: the own blow, read while Bolted Together's guard may be up, and
	// the critical strike chance and multiplier. The rest is priced when a bolt lands, against the enemy it strikes, so
	// an extra bolt meeting a bleeding enemy gains what a row against bleeding enemies gives (ruled by the coordinating
	// session 2026-12-10).
	const FCataclysmMinionBlowFigures Figures = BlowFiguresNow();

	const FVector From = GetActorLocation();
	FVector Aim = Target->GetActorLocation() - From;
	Aim.Z = 0.0f;
	Aim = Aim.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : Aim.GetSafeNormal();
	if (Aim.IsNearlyZero())
	{
		return 0;
	}

	// ONE RECORD FOR THE SHOT, so no enemy is struck by two of its bolts (`ACataclysmProjectile::JoinsAUse`).
	const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> Shot = MakeShared<TMap<TWeakObjectPtr<AActor>, int32>>();
	const auto FireOne = [this, &From, &Shot, &Figures](const FVector& Heading, float RangeCm, AActor* AimedAt,
														  float Factor, int32 Number) -> ACataclysmProjectile*
	{
		ACataclysmProjectile* Bolt = ACataclysmProjectile::Fire(
			this, From, From + Heading * RangeCm, ACataclysmProjectile::DefaultBodyRadiusCm, BoltSpeedCmPerSecond,
			/*InPierce=*/0, /*bInReturns=*/false,
			// A WHOLE SHOT'S PERCENT, which the bolt never prices by (it carries its machine's blow); above nought only so an
			// enemy's Void Aura may consume it as it consumes any projectile (`TakenByAVoidAura`).
			/*InDamagePercent=*/100.0f, TypeTags, /*bInBurns=*/false);
		if (Bolt)
		{
			Bolt->CarriesAMachinesBlow(this, AimedAt, Figures, Factor);
			Bolt->JoinsAUse(Shot, Number);
			BoltsOfTheLastShot.Add(Bolt);
			// DRESSED FIRST, so that what it wears begins at the body's hand or mouth with the rest of the shot.
			FCataclysmDeathLooks::DressABolt(*this, *Bolt);
			// AS FAR AS THE ENEMY IT IS SHOT AT, and for one that flies straight as far as it flies.
			UCataclysmMinionBodyComponent::Throws(*this, *Bolt,
												  AimedAt ? static_cast<float>(FVector::Dist2D(From, AimedAt->GetActorLocation())) : RangeCm);
		}
		return Bolt;
	};

	// EVERY BOLT'S FACTOR (WAR-XB-S-1): 1 unless the summoner holds `machine_every_bolt_less_percent` for this machine.
	const float EveryBolt = EveryBoltDamageFactor();

	// THE MAIN BOLT, at the target, turning toward it as it flies, with room to reach a target that moves away.
	int32 Fired = FireOne(Aim, ReachCm * MainBoltRangeReachMultiple, Target, EveryBolt, 1) ? 1 : 0;

	// AND EACH EXTRA BOLT, STRAIGHT, AT ITS ANGLE, FOR THE MACHINE'S REACH, at its own factor times every bolt's.
	for (int32 Index = 0; Index < Extra.Num(); ++Index)
	{
		const FVector Heading = Aim.RotateAngleAxis(ExtraBoltDegrees(Index), FVector::UpVector);
		Fired += FireOne(Heading, ReachCm, /*AimedAt=*/nullptr, Extra[Index].DamageFactor * EveryBolt, Index + 2) ? 1 : 0;
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("MACHINE SHOT: %s (%s) fired %d bolt(s) at %s, own blow %.1f"), *TypeName,
		   *GetName(), Fired, *GetNameSafe(Target), Figures.OwnBlow);
	return Fired;
}

FCataclysmMinionBlowFigures ACataclysmMinion::BlowFiguresNow() const
{
	// THE PART OF A BLOW FIXED WHEN IT IS FIRED (ruled by the coordinating session 2026-12-10): the own blow, with a scrap
	// trap's multiplier, Bolted Together's "more", that of a shot a row asked for as they stand now, and a spike trap's for
	// which old traps made room (Overwhelming Presence, 2026-12-21), and Master's Edge's critical strike figures.
	FCataclysmMinionBlowFigures Figures;
	Figures.OwnBlow = (bIsWarhound ? WarhoundBlow() : OwnDamagePerHit) * (bIsScrapTrap ? ScrapShotMultiplier : 1.0f)
		* BoltedMoreMultiplier() * AskedShotMultiplier * (1.0f + MadeRoomMorePercent / 100.0f);
	UCataclysmNecromancerArmy::CriticalFiguresFor(this, Figures.CritChancePercent, Figures.CritMultiplierPercent);
	return Figures;
}

float ACataclysmMinion::PriceBlowAgainst(AActor* Target, const FCataclysmMinionBlowFigures& Figures, bool* bOutCritical)
{
	if (bOutCritical)
	{
		*bOutCritical = false;
	}
	// THE FIGURE ONE BLOW OF THIS MINION'S SENDS AT `Target`, before the enemy's defences: the own blow fixed at the
	// firing (`Figures`), then everything read against `Target` now -- the creature level factor, the summoner's rows
	// that name machines, the summoner's minion damage, this minion's own modifiers -- and its critical strike, rolled
	// here at the carried chance. A bolt calls this when it lands, so each bolt of a shot rolls its own. Nought for a
	// minion whose own blow is nought.
	if (!IsValid(Summoner) || !IsValid(Target))
	{
		return 0.0f;
	}
	const float OwnBlow = Figures.OwnBlow;
	if (OwnBlow <= 0.0f)
	{
		return 0.0f;
	}
	// AND THE SUMMONER'S INCREASED MINION DAMAGE ON TOP, WHICH IS NEW. Issue
	// #898. Until this, `game/Data/Affixes.csv` granted `minion_damage` and
	// nothing in the engine read it.
	//
	// HERE RATHER THAN AT THE SUMMONING, so that it is not a snapshot. A
	// player who changes gear sees this blow change on the next swing, the
	// same way `UCataclysmCommand::AttackIntervalScaleFor` already reads
	// minion attack speed fresh. Only health is frozen, because it is a
	// pool; `Spawn` records why.
	//
	// THE BRANCH STILL TESTS THE TYPE ROW'S OWN FIGURE, NOT THIS ONE. A
	// multiplier of zero must not send a typed minion down the typeless
	// fallback below, which deals a share of the summoner's weapon and is a
	// different rule entirely.
	//
	// AND AGAINST THE CHARACTER STRUCK, SINCE ISSUE #1515, so a row asking
	// whether the summoner damaged it recently -- Set Upon, Set the Pack
	// On -- can hold, and a "more" row counts.
	//
	// AND A MACHINE'S BLOW TAKES ITS SUMMONER'S attack_damage ROWS THAT NAME
	// `Type.Deployable`, AND ONLY THOSE. Issue #1833, deployable Part 1,
	// ruled 2026-09-25: a modifier naming gadgets reaches a gadget's blow.
	// attack_damage alone, because "Gadgets deal 20%-40% increased damage"
	// is written on attack_damage and spell_damage both, and reading both
	// would count one sentence twice; a machine's bolt is an attack.
	//
	// AND THE LEVEL OF THE SKILL THAT SUMMONED IT, ON A CREATURE, IN THE BASE. Issue #2764, slice 2b, by the owner's
	// ruling of 2026-11-19 ("Yes, they scale too"): a level multiplies the skill's damage, and an imp's blow is its
	// skill's damage, so the factor sits where a skill hit's sits, under the increases and the "more" multipliers.
	// Read once at its summoning (`LevelFactorOnCreatures`); 1 for a minion no levelling skill made, and on anything
	// that is not a creature, as a skill's blow on its own user keeps its figure.
	float Own = OwnBlow * (Cast<const ACataclysmEnemyCharacter>(Target) ? LevelFactorOnCreatures : 1.0f);
	if (IsDeployable())
	{
		if (const UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(
					UCataclysmTargeting::AbilitySystemOf(Summoner)))
		{
			// WITH THE MACHINE'S AGE, which the two age rows read. Issue
			// #1833, deployable Part 2.
			// THE ROWS NAMING `Type.Deployable` OR, SINCE 2026-11-25, `Type.Gadget`: a row naming the second still
			// requires it, so it reaches this blow only when this machine's tags carry it, which a trap's do not.
			// AND NAMING THIS MACHINE SINCE 2026-12-21, so what is held on it and its health are judged: the damage of
			// Overcharge, Last Stand Protocol and Jury Rigged then reaches a Bolt Turret and a Ballista.
			Own = Theirs->StatNamingTagAppliedTo(
				FName(TEXT("attack_damage")), TagsNamingMachines(), Own, TypeTags, Target,
				GetGameTimeSinceCreation(), /*AskingMinion=*/this);
		}
	}
	// AND THE MINION'S OWN BUFFS, SINCE ISSUE #1771, ruled 2026-09-30. A
	// minion's hits are its own, so a buff written onto its own ability
	// system -- an aura's ally bonus is the one writer today -- reaches its
	// blow, through the one reader of that list, with the minion's type
	// tags as the blow's. The summoner's multiplier above reads the
	// summoner's stat lines, a different list, so nothing is counted twice.
	return UCataclysmSkillEffects::ModifiedDamage(
		UCataclysmTargeting::AbilitySystemOf(this),
		Own * UCataclysmCommand::SummonerMultiplierAgainst(Summoner, TEXT("minion_damage"), Target, TypeTags,
														   /*AskingMinion=*/this)
			// AND MASTER'S EDGE'S CRITICAL STRIKE, rolled for this blow: one with no such row (slice B, 2026-11-26).
			* UCataclysmNecromancerArmy::CriticalFactorFrom(this, Figures.CritChancePercent,
															Figures.CritMultiplierPercent, bOutCritical),
		TypeTags, /*SkillHealthCostPercent=*/-1.0f, /*MetresMovedBeforeBlow=*/-1.0f,
		/*TargetDistanceMetres=*/-1.0f, /*bTargetIsStaggered=*/false, Target);
}

const TCHAR* ACataclysmMinion::GadgetsBurstOnKillStat = TEXT("gadgets_burst_on_kill");

int32 ACataclysmMinion::LayTheEffectsItsBlowsLay(AActor* Target)
{
	if (!IsValid(Target) || UCataclysmSkillEffects::IsDead(this))
	{
		return 0;
	}

	// THROUGH `ApplyNamedEffect`, as a skill lays a named effect (`UCataclysmSkillTemplate::ApplyNamedEffectsTo`): the
	// row's magnitude, held to the effect's cap, and the skill's damage type for a Shred. THE MINION IS THE INSTIGATOR,
	// as it is of the blow; it carries no stat that lengthens or strengthens an effect, so the figures are the row's.
	int32 Laid = 0;
	const FCataclysmMadnessCause Because(SummoningSkillRow);
	const int32 Count = FMath::Min(EffectTagsItsBlowsLay.Num(), EffectSecondsItsBlowsLay.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (EffectSecondsItsBlowsLay[Index] > 0.0f
			&& UCataclysmSkillEffects::ApplyNamedEffect(this, Target, EffectTagsItsBlowsLay[Index],
														EffectSecondsItsBlowsLay[Index], EffectMagnitudeItsBlowsLay,
														EffectDamageTypeItsBlowsLay))
		{
			++Laid;
		}
	}
	return Laid;
}

const TCHAR* ACataclysmMinion::LifetimeRenewedEverySecondsStat =
	TEXT("minion_lifetime_renewed_every_seconds");

bool ACataclysmMinion::RenewLifetimeIfRekindled()
{
	// A BODY, A MACHINE, OR ONE WITH NO LIFETIME IS NEVER KEPT. A dead minion's body is removed by the same call
	// `DeadBodySeconds` after its death; a deployable is a machine and not one of the Ritualist's minions.
	if (UCataclysmSkillEffects::IsDead(this) || IsDeployable() || GrantedLifetimeSeconds <= 0.0f)
	{
		return false;
	}

	AActor* Commander = Summoner.Get();
	UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(
		UCataclysmTargeting::AbilitySystemOf(Commander));
	if (!Theirs || UCataclysmSkillEffects::IsDead(Commander))
	{
		return false;
	}

	// THE KEYSTONE'S INTERVAL IS ITS ROW'S FIGURE, and above nought IS the keystone being held. The clock is the summoner's, so one renewal in five seconds whatever is expiring.
	const float Every = Theirs->StatForSkill(FName(LifetimeRenewedEverySecondsStat), FGameplayTagContainer(), 0.0f);
	if (Every <= 0.0f || !Theirs->MayRenewMinionLifetime())
	{
		return false;
	}

	// THE WHOLE LIFETIME IT WAS GIVEN, "it stays for that long again". Its reserve stays held, because it is the
	// same minion: nothing was lost and nothing is made.
	SetLifeSpan(GrantedLifetimeSeconds);
	Theirs->NoteMinionLifetimeRenewed(Every);
	++TimesLifetimeRenewed;
	return true;
}

void ACataclysmMinion::LifeSpanExpired()
{
	if (RenewLifetimeIfRekindled())
	{
		return;
	}
	// RIPENED, AFTER REKINDLED: a minion kept for its time again has not reached its end. The finishing of the Death
	// Cataclysm, slice C (2026-11-26): "A minion of yours whose lifespan ends without being detonated has a 10% chance per
	// point to explode anyway". Its explosion destroys it, so nothing below runs.
	if (UCataclysmDetonation::RipenAtLifespanEnd(this))
	{
		return;
	}
	// A GADGET WHOSE LIFE SPAN RAN OUT IS ANNOUNCED, as `gadget_expired`, with its tags, naming it, before it goes. Ruled
	// in the vow survey of 2026-11-25 ("a gadget expiring raises an event") and built for Scrap Mines (V5b1). A gadget
	// only (`IsGadget`): a trap's expiry still raises nothing.
	if (IsGadget())
	{
		if (UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner)))
		{
			const FGameplayTagContainer GadgetTags = TypeTags;
			Theirs->ActOnEvent(FName(TEXT("gadget_expired")), &GadgetTags, /*EventAmount=*/0.0f, /*bLanded=*/true, this);
		}
	}
	UCataclysmMinionBodyComponent::Ends(*this, ECataclysmBodyEnd::Expired);
	Super::LifeSpanExpired();
}

ACataclysmMinion* ACataclysmMinion::LeaveScrapTrapOf(const ACataclysmMinion* Gone, float ShotMultiplier,
													 float TriggerRadiusCm)
{
	AActor* const Player = IsValid(Gone) ? Gone->Summoner.Get() : nullptr;
	if (!Player || !Gone->IsGadget() || Gone->IsScrapTrap() || ShotMultiplier <= 0.0f || TriggerRadiusCm <= 0.0f)
	{
		return nullptr;
	}
	ACataclysmMinion* Scrap =
		Spawn(Player, Gone->GetActorLocation(), SkillTrapSeconds, /*bBurns=*/false, Gone->TypeName);
	if (!Scrap)
	{
		return nullptr;
	}
	// A TRAP NOW, AND INERT AS A GADGET. The slot is kept, so a skill gadget's scrap casts its slot's skill.
	const FGameplayTag Trap = TagOfATrap();
	if (Trap.IsValid())
	{
		Scrap->TypeTags.AddTag(Trap);
	}
	Scrap->bIsScrapTrap = true;
	UCataclysmMinionBodyComponent::LooksAsPlacedBy(*Scrap, Gone->SummoningSkillRow);
	Scrap->SkillGadgetSlot = Gone->SkillGadgetSlot;
	// AND WHAT A BOLTED GADGET HELD, so its scrap trap's shot fires the whole list (V5c, BT3).
	Scrap->BoltedAttacks = Gone->BoltedAttacks;
	Scrap->GadgetsBoltedIn = Gone->GadgetsBoltedIn;
	Scrap->ScrapShotMultiplier = ShotMultiplier;
	Scrap->ScrapTriggerRadiusCm = TriggerRadiusCm;
	Scrap->ScrapArmsAtAgeSeconds = Scrap->GetGameTimeSinceCreation()
		+ SkillTrapArmingSecondsFor(Player, Scrap->TypeTags, Scrap);
	Scrap->SetActorScale3D(Gone->GetActorScale3D() * 0.5f);
	return Scrap;
}

bool ACataclysmMinion::StepScrapTrap()
{
	if (!bIsScrapTrap || IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(this)
		|| GetGameTimeSinceCreation() < ScrapArmsAtAgeSeconds - SkillGadgetClockAllowanceSeconds)
	{
		return false;
	}
	TArray<AActor*> Within = HostilesWithin(ScrapTriggerRadiusCm);
	// THE SCRAP OF A TOUCH OFF GADGET ONLY BY AN ENEMY THAT BURNS, as Touch Off's own trap (2026-12-23).
	if (const FCataclysmWeaponSkill* const Held = SkillHeldOn(Summoner, SkillGadgetSlot); Held && NeedsABurningEnemy(*Held))
	{
		Within.RemoveAll([](const AActor* One) { return !Burns(One); });
	}
	return !Within.IsEmpty() && FireScrapTrapAt(Within[0]);
}

bool ACataclysmMinion::FireScrapTrapAt(AActor* Enemy)
{
	if (!bIsScrapTrap || !IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || IsActorBeingDestroyed())
	{
		return false;
	}
	// NOT USED UP ON A TOUCH OFF THAT WOULD REFUSE ITSELF, whatever sets the trap off (2026-12-23).
	if (const FCataclysmWeaponSkill* const Held = SkillHeldOn(Summoner, SkillGadgetSlot); Held && WaitsForAFire(*Held))
	{
		return false;
	}
	// KEPT AMONG ITS PLAYER'S USED-UP TRAPS BEFORE IT CASTS, so every blow of a skill it casts, a late one too, is priced and
	// announced as a trap's (`SpentSkillTrapNamed`). A machine's own blow reads its type tags and asks nothing of this.
	if (UCataclysmAbilitySystemComponent* const Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner)))
	{
		Theirs->NoteSkillTrapSpent(this, TypeTags);
	}
	bool bFired = false;
	if (SkillGadgetSlot != ECataclysmAbilitySlot::None)
	{
		bFired = CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, Enemy, ScrapShotMultiplier);
	}
	else
	{
		TGuardValue<bool> Firing(bScrapTrapFiring, true);
		AttackTarget(Enemy);
		bFired = true;
	}
	UCataclysmMinionBodyComponent::GoesOff(*this, Enemy);
	// USED UP, as a skill trap is: destroyed, with no death, so no `gadget_destroyed` and no second scrap.
	Destroy();
	return bFired;
}

void ACataclysmMinion::HandleDeath()
{
	// THE TAG AND NOTHING ELSE. Issue #1518. Every reader that asks whether a
	// character is alive asks `UCataclysmSkillEffects::IsDead`, which reads this
	// tag, and before this override a minion never took it: the base class's
	// `HandleDeath` is empty and this class did not override it, so a minion at
	// zero health went on answering "alive" for ever.
	//
	// `MarkDead` REFUSES A SECOND TIME, which is what makes a death happen once
	// however many writes at zero health reach it -- a burn ticking on a body,
	// two blows in the same frame.
	//
	// AND A SECOND DEATH DOES NOTHING HERE EITHER. Issue #1528. Until then
	// this ignored what `MarkDead` answered, so a second call still ran the
	// explosion below, and a minion that exploded could explode twice. Found
	// while changing this function and fixed in the same change, ruled
	// 2026-09-30.
	if (!UCataclysmSkillEffects::MarkDead(this))
	{
		return;
	}
	EndItsAura();
	// NOR DOES A BODY THAT DIED IN THE MIDDLE OF A CHARGE GO ON SHOWING IT.
	FCataclysmSkillVisuals::EndLasting(ChargeLooks);

	// A MINION KILLED IS SAID, ONCE, with what it was and what killed it. The coordinating session, 2026-12-20: the
	// owner's tier 2 play logged no minion's death, so the cause could only be guessed from the blows. Here, after
	// `MarkDead`, so a second call says nothing; before the explosion below, which destroys this actor.
	if (const UCataclysmAbilitySystemComponent* Own =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(this)))
	{
		const UWorld* World = GetWorld();
		UE_LOG(LogCataclysm, Display, TEXT("%s"),
			   *FCataclysmHitLog::MinionDiedLine(
				   this, TypeName,
				   Own->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()),
				   GetGameTimeSinceCreation(), Own->GetLastBlow(), World ? World->GetTimeSeconds() : 0.0,
				   Own->GetHealthLostToDamageOverTime()));
	}

	// A GADGET KILLED IS A GADGET DESTROYED, told to its summoner before the
	// explosion below can return. Issue #1833 group D part 5, ruled 2026-10-01:
	// "destroyed" means killed, so a gadget whose lifespan runs out, or one
	// destroyed without being killed, raises nothing; neither reaches this
	// function. A gadget is what `IsDeployable` says, traps included.
	//
	// A SKILL TRAP'S DEATH RAISES NOTHING, ruled 2026-10-19 (T14: `gadget_destroyed` narrowed to gadgets, "a trap's death
	// raises nothing until a row needs it"). Narrowed for the skill trap alone: a Spike Trap still raises it, because the
	// owner's no-War mandate leaves Iron Fortress's traps as they are (T15) and merged tests assert it does.
	if (IsDeployable() && !IsSkillTrap())
	{
		if (UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Summoner)))
		{
			Theirs->NoteGadgetDestroyed(this, TypeTags);
		}
	}

	// AND IT MAY BLOW UP ON THE WAY OUT. Issue #1515.
	// `Ritualist_keystone_b_kB` Every One Bursts: "Every minion explodes when
	// it dies, with the radius and damage of the skill that brought it."
	//
	// THE SUMMONER'S STAT DECIDES, NOT THE MINION'S. What the player chose is
	// on the player, and `Explode` already reads the summoner for everything
	// else the blow needs.
	//
	// BOTH FIGURES MUST BE THERE. A minion nobody told what its explosion is
	// does not explode, because `Explode` destroys the actor whether or not it
	// finds anything to hurt; it leaves the level the quiet way below instead.
	//
	// THE FERVOUR A SUMMONER GAINS FOR LOSING A MINION IS ALREADY SAFE. It is
	// granted before this runs, and `CataclysmVitalAttributeSet.cpp` says why:
	// a death handler may remove the actor, and the code that finds the
	// commander cannot walk the ownership chain of one that is leaving.
	// AND THE POOL IT LEAVES, where its commander's row says so. Ruled 2026-10-06. BEFORE THE EXPLOSION, which
	// destroys this actor: a minion that explodes was killed too, and leaves its pool as well.
	LeaveChaosPool();

	if (ExplodesOnDeath())
	{
		Explode();
		return;
	}

	// A MINION THAT DIED QUIETLY STOPS AT ONCE AND IS GONE HALF A SECOND
	// LATER. Issue #1528, ruled 2026-09-30. Until then the body stood where it
	// died, with its collision and its tick, until the lifespan `Spawn` gave
	// it ran out: an imp killed a second after its summoning stood for
	// nineteen more. Gadgets are minions and are included, ruled the same day:
	// a destroyed turret standing until its lifespan ends is the same fault.
	//
	// WHAT STOPS AT ONCE is what the enemy's death stops, for the same
	// reasons `ACataclysmEnemyCharacter::HandleDeath` gives: its movement
	// (`DisableMovement` also clears the velocity) and its collision, so the
	// body neither blocks anything nor is found by an overlap search. Not its
	// tick, which the enemy also stops: a minion's actor never ticks, because
	// the constructor sets `bCanEverTick` false.
	// Not copied from there: loot and the run record, which a summoned thing
	// does not have.
	//
	// WHY A DELAY RATHER THAN `Destroy`. The code after a lethal blow draws
	// the blow's impact and damage number on the actor it struck; destroyed
	// in the same call, the killing blow on a minion would show neither. Half
	// a second is a judgement, not a figure from the design or research.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DisableMovement();
	}
	SetActorEnableCollision(false);
	UCataclysmMinionBodyComponent::Ends(*this, ECataclysmBodyEnd::Killed);
	SetLifeSpan(DeadBodySeconds);
}

ACataclysmGroundZone* ACataclysmMinion::LeaveChaosPool()
{
	// "YOUR MINIONS" ARE WHATEVER CARRIES `Type.Minion`. Ruled 2026-10-06. Every row of the minion type table
	// carries it today, the Bolt Turret, the Ballista and the Spike Trap included; a minion with no type row has
	// no tags and leaves nothing.
	const FGameplayTag MinionTag = FGameplayTag::RequestGameplayTag(
		FName(TEXT("Type.Minion")), /*ErrorIfNotFound=*/false);
	if (!IsValid(Summoner) || !MinionTag.IsValid() || !TypeTags.HasTag(MinionTag)
		|| SummonerStat(Summoner, UCataclysmDamageCalculation::MinionsLeaveChaosPoolsStat) <= 0.0f)
	{
		return nullptr;
	}

	// A SHARE OF ITS OWN BLOW, the figure settled when it was summoned. Its explosion takes its summoner's minion
	// damage on top of that figure since issue #340 (`Explode`); this pool was not part of that ruling and still does
	// not. A sweep is dealt as direct damage by the commander, so nothing of the commander's raises it after this.
	const float PerSweep = OwnDamagePerHit * ChaosPoolPercentOfOwnBlow / 100.0f;
	if (PerSweep <= 0.0f)
	{
		return nullptr;
	}

	static const FName Chaos(TEXT("Chaos"));
	return UCataclysmSkillTemplate::LeaveAZoneFor(
		Summoner, GetActorLocation(), GetActorLocation(), ChaosPoolRadiusCm, ChaosPoolSeconds, PerSweep,
		TypeTags, /*HandedDamageType=*/Chaos, /*AilmentOfType=*/Chaos,
		// NO SKILL LEFT IT: the minion's death did, so its sweeps name none, as before issue #1585.
		/*LeftBy=*/nullptr,
		/*DrawnAsType=*/NAME_None,
		// ONE KEY PER OWNER: pools where minions die together merge and grow. Ruled 2026-12-06.
		/*MergesAs=*/UCataclysmSkillTemplate::ChaosPoolMergeKey);
}

bool ACataclysmMinion::ExplodesOnDeath() const
{
	return ExplosionRadiusCm > 0.0f && ExplosionPercentOfOwnDamage > 0.0f
		&& SummonerStat(Summoner, TEXT("minion_explodes_on_death")) > 0.0f;
}

void ACataclysmMinion::RecordExplosionRadius(float RadiusCm)
{
	ExplosionRadiusCm = RadiusCm;
}

float ACataclysmMinion::ExplodeSetOffBy(UCataclysmSkillTemplate* SetOffBy, float ShareOfFigure,
										FCataclysmStruckOnce* Together)
{
	AActor* Caster = SetOffBy ? SetOffBy->GetAvatarActorFromActorInfo() : nullptr;
	if (!IsValid(Caster) || ExplosionRadiusCm <= 0.0f)
	{
		// NO SKILL'S HIT TO DEAL, SO ITS OWN, AND STILL A DETONATION: the same two stats of the summoner's and the same
		// share as a skill's below, and a figure for Lingering Rot. The Necromancer tree edit's change 7, 2026-12-21.
		return BurstOfItsOwn(UCataclysmDetonation::DamageMultiplierFor(this) * FMath::Max(0.0f, ShareOfFigure),
							 UCataclysmDetonation::AreaMultiplierFor(this), Together);
	}
	bGoingOff = true;

	// THE SKILL'S AREA HIT, CENTRED ON THIS MINION: 200% of the caster's weapon damage, the skill named so its level
	// factor and its tags apply, times the summoner's `minion_explosion_damage` (Volatile, `Ritualist_basic_b_b2`, the
	// one row stating it on 2026-11-26), which every explosion takes.
	// AND A DETONATION'S OWN TWO, the finishing of the Death Cataclysm, slice C (2026-11-26): the summoner's
	// `minion_detonation_damage` on the figure and `minion_detonation_area` on the radius (`UCataclysmDetonation`), and
	// the share of the whole figure the caller asks for, Mass Grave's 40% for each minion it chains to.
	const float Percent = DetonatedPercentOfWeaponDamage
		* UCataclysmCommand::SummonerMultiplierFor(Summoner, TEXT("minion_explosion_damage"), TypeTags)
		* UCataclysmDetonation::DamageMultiplierFor(this) * FMath::Max(0.0f, ShareOfFigure);
	const float BlastCm = ExplosionRadiusCm * UCataclysmSecondSelf::AreaMultiplierFor(this) * UCataclysmDetonation::AreaMultiplierFor(this);
	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, GetActorLocation(), BlastCm);
	FCataclysmDeathLooks::ShowABurst(*this, TypeName, GetActorLocation(), BlastCm);
	FCataclysmHitDelivery Delivery;
	Delivery.bIsArea = true;
	Delivery.Skill = SetOffBy;
	// AND THAT A MINION MADE IT, though the hit and the kill are the caster's: "an enemy dies ... to one of your minions"
	// (the Necromancer's starting node, 2026-12-21).
	Delivery.bIsAMinionsDetonation = true;
	float Sent = 0.0f;
	float Worth = 0.0f;
	// ONE BLAST OF ITS SKILL'S GROUP (`UCataclysmSkillTemplate::DetonationsStruck`, the shotgun stat ruled 2026-12-05): an
	// enemy another blast of the same landing struck is not struck by this one. Mass Grave's chain sets its minions off
	// with the same skill, so they are of the same group. Null for a skill that can shotgun, or with no group open.
	// OR ONE OF THE RELEASES THAT MAKE ONE FOLLOWER'S ROOM, whose record the caller holds (`Together`): those minions may
	// have been raised by different skills, so no one skill's group is theirs.
	FCataclysmStruckOnce* const Group = Together ? Together : SetOffBy->DetonationsStruck.Get();
	for (AActor* Target : Caught)
	{
		if (IsValid(Target) && !UCataclysmSkillEffects::IsDead(Target) && FCataclysmStruckOnce::MayStrike(Group, Target))
		{
			const float Landed =
				UCataclysmSkillEffects::ApplyHit(Caster, Target, Percent, SetOffBy->SkillTagsForStats(), Delivery);
			if (Landed > 0.0f)
			{
				FCataclysmStruckOnce::NoteStruck(Group, Target);
			}
			Sent = FMath::Max(Sent, Landed);
			// WITHOUT THE SKILL'S LEVEL, which `ApplyHit` put on a creature's hit and the ground left puts on it again.
			// Issue #3497.
			Worth = FMath::Max(Worth, Landed / static_cast<float>(UCataclysmSkillLevels::DamageFactorFor(
												   SetOffBy, NAME_None, Caster, Target)));
		}
	}
	UE_LOG(LogCataclysm, Display,
		TEXT("MINION BLAST: %s (%s) on %d enem%s at %.0f%% of its caster's weapon damage, set off by %s; the largest "
			 "landed %.1f"),
		*TypeName, *GetName(), Caught.Num(), Caught.Num() == 1 ? TEXT("y") : TEXT("ies"), Percent,
		*SetOffBy->SkillName, Sent);

	// WHAT IT WAS WORTH, for Lingering Rot's share: the largest the blast sent, and with nothing caught the figure it
	// would have sent, priced by the caster's own modifiers as `ApplyHit` prices it, before any defender. BOTH BEFORE THE
	// SKILL'S LEVEL, which the ground counts itself.
	const float Figure = Worth > 0.0f
		? Worth
		: UCataclysmSkillEffects::ModifiedDamage(
			  UCataclysmTargeting::AbilitySystemOf(Caster),
			  UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(Caster)) * Percent / 100.0f,
			  SetOffBy->SkillTagsForStats());
	Destroy();
	return Figure;
}

void ACataclysmMinion::Explode()
{
	ExplodeAsOneOf(/*OncePerTarget=*/nullptr);
}

void ACataclysmMinion::ExplodeAsOneOf(FCataclysmStruckOnce* OncePerTarget)
{
	BurstOfItsOwn(/*DamageMultiplier=*/1.0f, /*AreaMultiplier=*/1.0f, OncePerTarget);
}

float ACataclysmMinion::BurstOfItsOwn(float DamageMultiplier, float AreaMultiplier, FCataclysmStruckOnce* OncePerTarget)
{
	bGoingOff = true;

	// WHAT IT IS WORTH IS ITS OWN BLOW, NOT ITS SUMMONER'S WEAPON. Issue
	// #1515. `game/Data/MinionTypes.csv` states the share -- the owner's
	// figure of 2026-09-17 is three of its own blows for every kind -- and
	// until then the caller passed the summoning skill's damage percentage,
	// which `ApplyHit` read against the summoner's weapon.
	//
	// ITS BLOW AS DEALT, WITH THE SUMMONER'S MINION DAMAGE ON IT. Ruled
	// 2026-11-02 by the coordinating session under the owner's delegation,
	// issue #340: the explosion is a share of the blow `AttackTarget` deals, so
	// it takes the same multiplier -- gear's increased minion damage, a "more"
	// row, and the summoner's attribute through `game/Data/MinionScaling.csv` --
	// asked with this minion's own type tags, as a thrall's explosion already
	// was (`ThrallExplosionDamage`). THIS COMMENT USED TO SAY THE MULTIPLIER WAS
	// "IN THE BLOW ALREADY", which was false: `OwnDamagePerHit` is the type
	// row's figure raised by level and nothing else, and the multiplier is
	// applied in `AttackTarget` to the swing alone, so it never reached here.
	//
	// READ ONCE, WITH NO TARGET, because an explosion has many. The part of
	// minion damage conditioned on the enemy struck cannot apply, as for a
	// thrall. `minion_explosion_damage`, Volatile's stat, is a separate
	// multiplier below and is not read twice.
	const float OwnBlow = OwnDamagePerHit
		* UCataclysmCommand::SummonerMultiplierFor(Summoner, TEXT("minion_damage"), TypeTags, /*AskingMinion=*/this);
	const float Damage = OwnBlow * ExplosionPercentOfOwnDamage / 100.0f * DamageMultiplier;

	// WHAT THE BURST WAS WORTH, for a detonation's rot: the largest it sent, or what it would have sent.
	float Figure = 0.0f;
	if (IsValid(Summoner) && ExplosionRadiusCm > 0.0f && Damage > 0.0f)
	{
		// THE SUMMONER'S OWN STAT ON THE EXPLOSION'S DAMAGE. Issue #1515.
		// `Ritualist_basic_b_a2` Volatile: "+3% increased damage of the
		// explosion a minion leaves per point."
		//
		// HERE RATHER THAN AT A CALLER, so every cause of an explosion takes it.
		// The sentence names the explosion rather than what caused it.
		//
		// AREA OF EFFECT IS STILL NOT TAKEN, and that is unchanged: the
		// radius is the skill's stated figure, as the caller's comment in
		// `CataclysmSkillTemplates.cpp` records for issues #910 and #340.
		// This stat is the damage and only the damage.
		const float Scaled = Damage
			* UCataclysmCommand::SummonerMultiplierFor(Summoner, TEXT("minion_explosion_damage"), TypeTags);
		const float BlastCm = ExplosionRadiusCm * UCataclysmSecondSelf::AreaMultiplierFor(this) * AreaMultiplier;

		const TArray<AActor*> Caught =
			UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, GetActorLocation(), BlastCm);
		FCataclysmDeathLooks::ShowABurst(*this, TypeName, GetActorLocation(), BlastCm);

		// IT CREDITS NO SKILL. Every explosion is one a passive sets off -- `minion_explodes_on_death`, a death blast --
		// and damage a passive adds on top credits nothing (issue #2764, judgement 2). Summon Imp's cap explosion, the one
		// that credited the skill (slice 2b, Q-B), went with the cap: issue #2787, the owner's "Drop it with the cap".
		// A SKILL'S DETONATION IS `ExplodeSetOffBy`, which does credit its skill, since 2026-11-26.
		UE_LOG(LogCataclysm, Display, TEXT("MINION BLAST: %s (%s) on %d enem%s: sent %.1f each, its own blow's %.0f%%"),
			*TypeName, *GetName(), Caught.Num(), Caught.Num() == 1 ? TEXT("y") : TEXT("ies"), Scaled,
			ExplosionPercentOfOwnDamage * DamageMultiplier);

		for (AActor* Target : Caught)
		{
			// NOT AN ENEMY ANOTHER BURST OF THE SAME GROUP STRUCK (`ExplodeAsOneOf`, the shotgun stat ruled 2026-12-05):
			// neither struck nor burned by this one. Null for a minion exploding on its own, which strikes every enemy.
			if (!FCataclysmStruckOnce::MayStrike(OncePerTarget, Target))
			{
				continue;
			}

			// AREA DAMAGE: an explosion swept a sphere. The melee attack
			// above is a single blow and stays evadable. Issue #513.
			// AN AMOUNT, NOT A PERCENTAGE, SINCE ISSUE #1515: `ApplyHit` reads a
			// percentage against the INSTIGATOR'S weapon, which is the summoner's
			// and is exactly what a minion's blow must not use. `ApplyDirectDamage`
			// takes the figure as it stands, which is how `AttackTarget` deals a
			// typed minion's swing.
			//
			// AND THE MINION IS THE INSTIGATOR HERE TOO, for the reason its
			// swing gives above: an explosion is the minion's, not its
			// summoner's, and the summoner's own numbers must not be what the
			// blow is resolved against.
			//
			// AND THE MINION'S OWN BUFFS, as its swing reads them. Issue #1771,
			// ruled 2026-09-30: an explosion is a hit the minion deals.
			//
			// AND ITS SUMMONING SKILL'S LEVEL, ON A CREATURE, WHATEVER SET IT OFF. Issue #2764, slice 2b, ruled
			// 2026-11-20 (Q-B): "scaling follows the figure", and the figure is a share of this minion's own blow, which
			// `AttackTarget` multiplies by the same factor. `OwnDamagePerHit` above is the type row's figure and carries
			// no factor, so it is applied here, once.
			const float Landed = UCataclysmSkillEffects::ModifiedDamage(
				UCataclysmTargeting::AbilitySystemOf(this),
				Scaled * (Cast<const ACataclysmEnemyCharacter>(Target) ? LevelFactorOnCreatures : 1.0f), TypeTags,
				/*SkillHealthCostPercent=*/-1.0f, /*MetresMovedBeforeBlow=*/-1.0f,
				/*TargetDistanceMetres=*/-1.0f, /*bTargetIsStaggered=*/false, Target);
			float Dealt = 0.0f;
			FCataclysmDamageResult Exploded;
			if (UCataclysmSkillEffects::ApplyDirectDamage(this, Target, Landed, MinionDelivery(this, /*bIsArea=*/true),
														  &Exploded))
			{
				FCataclysmStruckOnce::NoteStruck(OncePerTarget, Target);
				Figure = FMath::Max(Figure, Landed);
				// AND UNDER CONDUIT ITS AILMENT ROLL, as any follower's blow makes (ruled 2026-12-20). Nothing without.
				UCataclysmAilments::RollForAFollowersBlow(
					this, Target, Exploded.Landed(), Exploded.DealtToHealth, Exploded.bWasCritical,
					Exploded.bEvaded || Exploded.bRefusedByImmunityToAttacker, Summoner.Get(), TypeTags, /*bArea=*/true,
					/*LevelFactor=*/1.0f, SummoningSkillRow, /*bAddChancesSetOnTheDefender=*/true,
					/*bOnlyUnderConduit=*/true);
			}
			Dealt = Landed;
			// Designed, for the reason the melee attack above records.
			//
			// AND NOT TESTED FOR EVASION, DELIBERATELY. An explosion is area
			// damage and `UCataclysmDamageCalculation::Resolve` does not roll
			// evasion against area damage at all, so the test the melee attack
			// above makes for issue #1156 could never fire here. A check that
			// cannot fail is worse than no check, because it reads as one.
			//
			// AND THE BURN CREDITS NOTHING, as the explosion credits nothing, AND IS SIZED BY THE SUMMONING SKILL'S LEVEL ON
			// A CREATURE, as the explosion is above. Issue #2784 (Q4): this said the burn was "a share of the explosion just
			// dealt" and passed no factor, and a burn is flat (`DoT_Burn`), not a share of anything.
			if (bBurnsWhatItHits)
			{
				UCataclysmSkillEffects::ApplyBurn(
					this, Target, Dealt,
					/*bScalesWithInstigator=*/false,
					/*bBurnIsDesigned=*/true, /*DealtBy=*/this, /*Skill=*/nullptr,
					/*SkillTagsWithNoSkill=*/nullptr, /*SkillRowWithNoSkill=*/NAME_None,
					/*LevelFactor=*/Cast<const ACataclysmEnemyCharacter>(Target) ? LevelFactorOnCreatures : 1.0f);
			}
		}

		// AND ITS SUMMONER, WHEN THIS IS A DEPLOYABLE, THE SUMMONER HOLDS THE ROW AND STANDS INSIDE THE SAME SPHERE. Ruled
		// 2026-10-19 (B2, B3, B5), for "Your deployables and traps deal full damage to you if you are within their blast
		// radius": the figure an enemy standing there is struck for, priced for the summoner, with the explosion's own
		// delivery; damage only, so no burn. A skill gadget deals nothing here, its own damage being nought.
		if (AActor* Wearer = UCataclysmDeployableSelfBlast::WearerInSphere(
				GetWorld(), Summoner.Get(), this, GetActorLocation(), BlastCm))
		{
			const float LandedOnTheWearer = UCataclysmSkillEffects::ModifiedDamage(
				UCataclysmTargeting::AbilitySystemOf(this), Scaled, TypeTags,
				/*SkillHealthCostPercent=*/-1.0f, /*MetresMovedBeforeBlow=*/-1.0f,
				/*TargetDistanceMetres=*/-1.0f, /*bTargetIsStaggered=*/false, Wearer);
			UCataclysmDeployableSelfBlast::StrikeWithADeathBlast(
				this, Wearer, LandedOnTheWearer, MinionDelivery(this, /*bIsArea=*/true));
		}

		// NOTHING STRUCK: what it would have sent, priced by this minion's own buffs, as a skill's detonation is priced by
		// its caster's (`ExplodeSetOffBy`).
		if (Figure <= 0.0f)
		{
			Figure = UCataclysmSkillEffects::ModifiedDamage(UCataclysmTargeting::AbilitySystemOf(this), Scaled, TypeTags);
		}
	}

	Destroy();
	return Figure;
}

const TCHAR* ACataclysmMinion::DeathBlastPercentOfMaximumHealthStat =
	TEXT("minion_death_blast_percent_of_maximum_health");
const TCHAR* ACataclysmMinion::DeathBlastRadiusMetresStat =
	TEXT("minion_death_blast_radius_metres");

int32 ACataclysmMinion::DeathBlast(AActor* Lost, const AActor* Commander)
{
	if (!IsValid(Lost) || !Commander)
	{
		return 0;
	}

	// BOTH FIGURES ARE THE COMMANDER'S, and either at nothing means no blast: a
	// share with no radius reaches nobody, and a radius with no share deals
	// nothing.
	const float Percent =
		SummonerStat(Commander, DeathBlastPercentOfMaximumHealthStat);
	const float RadiusMetres = SummonerStat(Commander, DeathBlastRadiusMetresStat);
	if (Percent <= 0.0f || RadiusMetres <= 0.0f)
	{
		return 0;
	}

	// THE DYING CREATURE'S OWN MAXIMUM, which is what "that minion's maximum
	// health" names. Read now, while it still has an ability system to read.
	const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Lost);
	const float Maximum = Its
		? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
		: 0.0f;
	const float Damage = Maximum * Percent / 100.0f;
	if (Damage <= 0.0f)
	{
		return 0;
	}

	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(
		Lost->GetWorld(), Lost, Lost->GetActorLocation(),
		RadiusMetres * 100.0f * UCataclysmSecondSelf::AreaMultiplierFor(Lost));

	// AREA DAMAGE WITH THE MINION'S OWN DELIVERY, as its explosion is, AND NOT
	// RETALIATED AGAINST. Area damage provokes retaliation, and retaliation is
	// paid back to whoever dealt the blow: here that is a creature whose death
	// is being handled, so a reflected blow would write its health again and
	// run the death a second time.
	FCataclysmHitDelivery Delivery = MinionDelivery(Lost, /*bIsArea=*/true);
	Delivery.bCannotBeRetaliatedAgainst = true;
	// AND DEATH DAMAGE WHERE THE COMMANDER'S ROW SAYS SO, Tyrant's Chains' six-piece, ruled 2026-10-18 (Q1). Shared
	// Ruin's own blast keeps the dying creature's type: its node states no flag.
	if (SummonerStat(Commander, DeathBlastDealsDeathStat) > 0.0f)
	{
		Delivery.DamageType = FName(TEXT("Death"));
	}

	// AND THE DYING CREATURE'S OWN BUFFS. Issue #1771, ruled 2026-09-30: the
	// blast is a hit it deals. A minion's type tags stand for the blow's; a
	// thrall has none, so only its unscoped buffs apply.
	const ACataclysmMinion* AsMinion = Cast<ACataclysmMinion>(Lost);
	const FGameplayTagContainer LostTags =
		AsMinion ? AsMinion->TypeTags : FGameplayTagContainer();
	for (AActor* Target : Caught)
	{
		const float Landed = UCataclysmSkillEffects::ModifiedDamage(
			Its, Damage, LostTags, /*SkillHealthCostPercent=*/-1.0f,
			/*MetresMovedBeforeBlow=*/-1.0f, /*TargetDistanceMetres=*/-1.0f,
			/*bTargetIsStaggered=*/false, Target);
		FCataclysmDamageResult Blasted;
		if (UCataclysmSkillEffects::ApplyDirectDamage(Lost, Target, Landed, Delivery, &Blasted))
		{
			// AND UNDER CONDUIT ITS AILMENT ROLL, as any follower's blow makes (ruled 2026-12-20). Nothing without.
			UCataclysmAilments::RollForAFollowersBlow(
				Lost, Target, Blasted.Landed(), Blasted.DealtToHealth, Blasted.bWasCritical,
				Blasted.bEvaded || Blasted.bRefusedByImmunityToAttacker, UCataclysmCommand::CommanderOf(Lost),
				AsMinion ? LostTags : UCataclysmCommand::ThrallMinionTags(), /*bArea=*/true, /*LevelFactor=*/1.0f,
				AsMinion ? AsMinion->SummoningSkillRow : NAME_None, /*bAddChancesSetOnTheDefender=*/true,
				/*bOnlyUnderConduit=*/true);
		}
	}

	// AND THE DYING DEPLOYABLE'S SUMMONER, WHEN IT HOLDS THE ROW AND STANDS INSIDE THE SAME SPHERE. Ruled 2026-10-19 (B2,
	// B3, B5), for "Your deployables and traps deal full damage to you if you are within their blast radius": the figure
	// an enemy standing there is struck for, priced for the summoner, with the blast's own delivery. Nobody for a thrall
	// or a minion that is no deployable. NOT IN THE COUNT RETURNED, which stays the enemies caught.
	if (AActor* Wearer = UCataclysmDeployableSelfBlast::WearerInSphere(
			Lost->GetWorld(), AsMinion ? AsMinion->Summoner.Get() : nullptr, Lost, Lost->GetActorLocation(),
			RadiusMetres * 100.0f * UCataclysmSecondSelf::AreaMultiplierFor(Lost)))
	{
		const float LandedOnTheWearer = UCataclysmSkillEffects::ModifiedDamage(
			Its, Damage, LostTags, /*SkillHealthCostPercent=*/-1.0f,
			/*MetresMovedBeforeBlow=*/-1.0f, /*TargetDistanceMetres=*/-1.0f,
			/*bTargetIsStaggered=*/false, Wearer);
		UCataclysmDeployableSelfBlast::StrikeWithADeathBlast(Lost, Wearer, LandedOnTheWearer, Delivery);
	}
	return Caught.Num();
}

float ACataclysmMinion::ThrallExplosionDamage(const AActor* Lost, const AActor* Commander)
{
	// A THRALL ONLY: a summoned minion's explosion is `Explode`'s, and a creature nobody commands is no thrall.
	if (!IsValid(Lost) || !Commander || Lost->IsA<ACataclysmMinion>()
		|| UCataclysmCommand::CommanderOf(Lost) != Commander
		|| SummonerStat(Commander, TEXT("minion_explodes_on_death")) <= 0.0f)
	{
		return 0.0f;
	}
	const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Lost);
	const float AttackDamage = Its
		? Its->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute())
		: 0.0f;
	// AS A `Minion.Creature`, for the reason `UCataclysmCommand::ThrallDamageMultiplierAgainst` gives (issue #340,
	// ruled 2026-11-02): its commander's Spirit reaches its explosion as it reaches its blow. Volatile's
	// `minion_explosion_damage` is still asked with no tags; no row of it carries one.
	const float OwnBlow = AttackDamage
		* UCataclysmCommand::SummonerMultiplierFor(Commander, TEXT("minion_damage"), UCataclysmCommand::ThrallMinionTags(),
												   /*AskingMinion=*/Lost);
	return OwnBlow * ThrallExplosionPercentOfOwnDamage / 100.0f
		* UCataclysmCommand::SummonerMultiplierFor(Commander, TEXT("minion_explosion_damage"), FGameplayTagContainer());
}

int32 ACataclysmMinion::ThrallBurst(AActor* Lost, const AActor* Commander)
{
	const float Damage = ThrallExplosionDamage(Lost, Commander);
	if (Damage <= 0.0f)
	{
		return 0;
	}

	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(
		Lost->GetWorld(), Lost, Lost->GetActorLocation(),
		ThrallExplosionRadiusCm * UCataclysmSecondSelf::AreaMultiplierFor(Lost));

	// AREA DAMAGE THE DYING THRALL DEALS, NOT RETALIATED AGAINST, for the reason `DeathBlast` gives: a reflected blow
	// would write the health of a creature whose death is being handled and run the death a second time.
	FCataclysmHitDelivery Delivery = MinionDelivery(Lost, /*bIsArea=*/true);
	Delivery.bCannotBeRetaliatedAgainst = true;
	const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Lost);
	for (AActor* Target : Caught)
	{
		// AND ITS OWN BUFFS, as Shared Ruin's blast reads a thrall's: unscoped only, a thrall having no type tags.
		const float Landed = UCataclysmSkillEffects::ModifiedDamage(
			Its, Damage, FGameplayTagContainer(), /*SkillHealthCostPercent=*/-1.0f,
			/*MetresMovedBeforeBlow=*/-1.0f, /*TargetDistanceMetres=*/-1.0f,
			/*bTargetIsStaggered=*/false, Target);
		FCataclysmDamageResult Burst;
		if (UCataclysmSkillEffects::ApplyDirectDamage(Lost, Target, Landed, Delivery, &Burst))
		{
			// AND UNDER CONDUIT ITS AILMENT ROLL, as any follower's blow makes (ruled 2026-12-20). Nothing without.
			UCataclysmAilments::RollForAFollowersBlow(
				Lost, Target, Burst.Landed(), Burst.DealtToHealth, Burst.bWasCritical,
				Burst.bEvaded || Burst.bRefusedByImmunityToAttacker, UCataclysmCommand::CommanderOf(Lost),
				UCataclysmCommand::ThrallMinionTags(), /*bArea=*/true, /*LevelFactor=*/1.0f, NAME_None,
				/*bAddChancesSetOnTheDefender=*/true, /*bOnlyUnderConduit=*/true);
		}
	}
	return Caught.Num();
}

// ==========================================================================
// Tyrant's Chains, six-piece. Owner's ruling #3 of 2026-10-17 and the
// coordinating session's rulings of 2026-10-18; the header carries them.
// ==========================================================================

const TCHAR* ACataclysmMinion::DeathBlastDealsDeathStat = TEXT("minion_death_blast_deals_death");
const TCHAR* ACataclysmMinion::TyrantsMinionSecondsStat = TEXT("minion_death_summons_tyrants_minion_seconds");
const TCHAR* ACataclysmMinion::TyrantsMinionTypeName = TEXT("TyrantsMinion");

ACataclysmMinion* ACataclysmMinion::TyrantsMinionOf(const AActor* Commander)
{
	// EVERYTHING THE COMMANDER COMMANDS, WHICH LEAVES OUT THE DEAD, nearest first, so one whose death is being handled
	// is not counted as standing.
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Commander))
	{
		ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
		if (IsValid(Minion) && Minion->bIsTyrantsMinion)
		{
			return Minion;
		}
	}
	return nullptr;
}

ACataclysmMinion* ACataclysmMinion::SummonTyrantsMinion(AActor* Commander, bool bLostWasTyrantsMinion,
														const FVector& Where)
{
	// ITS OWN DEATH SUMMONS NONE, ruling #3. A dead commander summons nothing, as a re-summon is refused for one.
	if (bLostWasTyrantsMinion || !IsValid(Commander) || UCataclysmSkillEffects::IsDead(Commander))
	{
		return nullptr;
	}
	const float Seconds = SummonerStat(Commander, TyrantsMinionSecondsStat);
	if (Seconds <= 0.0f)
	{
		return nullptr;
	}

	// A NEW ONE EVERY TIME, BESIDE ANY STANDING, since issue #2787: the owner's ruling of 2026-11-20 removed every count
	// cap on what reserves the class resource ("that's limiting on its own"), which replaced ruling #3's "at most one"
	// and its refresh. Its reserve is the limit.

	// AND THE POOL MUST HOLD ITS RESERVE, issue #2787: when it cannot, none is summoned. The lost one is dead, so its
	// own reserve has already left the total.
	const float Reserve = UCataclysmCommand::ReserveFor(
		Commander, TyrantsMinionFervourReserve, TagsOfType(TyrantsMinionTypeName));
	if (!UCataclysmCommand::HasRoomToReserve(Commander, Reserve))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("%s has no room in its pool for a Tyrant's Minion reserving %.0f Fervour, so none was summoned."),
			*Commander->GetName(), Reserve);
		return nullptr;
	}

	// WHERE THE LOST ONE STOOD, a judgement: the sentence says only that it is summoned. Told no explosion radius,
	// as no summon skill made it, so Every One Bursts does not explode it; Shared Ruin's blast and this bonus's do.
	ACataclysmMinion* Made = Spawn(Commander, Where, Seconds, /*bBurns=*/false, FString(TyrantsMinionTypeName));
	if (Made)
	{
		Made->bIsTyrantsMinion = true;
		UCataclysmCommand::HoldReserve(Commander, Made, Reserve);
	}
	return Made;
}

// ==========================================================================
// Warlord's Will, six-piece. Owner's ruling #6 of 2026-10-17 and the
// coordinating session's rulings of 2026-10-18; the header carries them.
// ==========================================================================

const TCHAR* ACataclysmMinion::WarhoundChanceStat = TEXT("warhound_summon_chance");
const TCHAR* ACataclysmMinion::WarhoundSecondsStat = TEXT("warhound_seconds");
const TCHAR* ACataclysmMinion::WarhoundArmourPercentStat = TEXT("warhound_percent_of_armor");
const TCHAR* ACataclysmMinion::WarhoundTauntSecondsStat = TEXT("warhound_taunt_seconds");
const TCHAR* ACataclysmMinion::WarhoundTypeName = TEXT("Warhound");

const TCHAR* ACataclysmMinion::FoulWakeDecoyTypeName = TEXT("FoulWakeDecoy");

ACataclysmMinion* ACataclysmMinion::LeaveFoulWakeDecoy(AActor* Summoner, const FVector& Where, float Seconds,
														float TauntRadiusCm, float TauntEverySeconds)
{
	if (!IsValid(Summoner) || UCataclysmSkillEffects::IsDead(Summoner) || Seconds <= 0.0f)
	{
		return nullptr;
	}

	// AND THE POOL MUST HOLD ITS RESERVE, as for every minion (ruled 2026-12-19): when it cannot, no decoy is left.
	const FGameplayTagContainer Tags = TagsOfType(FoulWakeDecoyTypeName);
	const float Reserve = UCataclysmCommand::ReserveFor(Summoner, FoulWakeDecoyFervourReserve, Tags);
	if (!UCataclysmCommand::HasRoomToReserve(Summoner, Reserve))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("%s has no room in its pool for Foul Wake's decoy reserving %.0f Fervour, so none was left."),
			*Summoner->GetName(), Reserve);
		return nullptr;
	}

	// A LITTLE LONGER THAN ITS SECONDS, so its own lifetime never takes it before the burst that removes it.
	ACataclysmMinion* Made = Spawn(Summoner, Where, Seconds + 1.0f, /*bBurns=*/false, FString(FoulWakeDecoyTypeName));
	if (!Made)
	{
		return nullptr;
	}
	Made->bIsFoulWakeDecoy = true;
	// ITS 300 IS THE SENTENCE'S FIGURE, NOT ITS TYPE ROW'S, so it does not follow the row live (step 3, 2026-12-20).
	UCataclysmNecromancerArmy::StopFollowingTheRow(Made);

	// ITS 300, NOT RAISED BY LEVEL OR BY `minion_health`, which `Spawn` applies. Maximum first, then current, as `Spawn`
	// sets health and says why.
	if (Made->AbilitySystemComponent)
	{
		Made->AbilitySystemComponent->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(),
															  FoulWakeDecoyHealth);
		Made->AbilitySystemComponent->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
															  FoulWakeDecoyHealth);
	}
	UCataclysmCommand::HoldReserve(Summoner, Made, Reserve);
	Made->BeginTaunting(TauntRadiusCm, TauntEverySeconds);
	return Made;
}

/**
 * Pins the roll `RollForWarhoundOnHitTaken` makes against its chance, 0 to 100, for tests. Negative, the default, rolls
 * at random. A roll below the chance summons; one equal to it does not.
 */
static TAutoConsoleVariable<float> CVarWarhoundRoll(
	TEXT("Cataclysm.WarhoundRoll"), -1.0f,
	TEXT("Pins the roll a Warlord's Will six-piece wearer makes for a Warhound when struck, 0 to 100. Negative rolls."),
	ECVF_Default);

namespace
{
	/**
	 * When each wearer last summoned or refreshed its Warhound, in its world's seconds, keyed weakly. HELD HERE AND NOT
	 * ON THE ABILITY SYSTEM, as `UCataclysmGroundPound` keeps its clocks. A gone wearer's entry is dropped when the next
	 * is written.
	 */
	TMap<TWeakObjectPtr<AActor>, float>& WarhoundSummonedAt()
	{
		static TMap<TWeakObjectPtr<AActor>, float> Held;
		return Held;
	}
}

ACataclysmMinion* ACataclysmMinion::WarhoundOf(const AActor* Summoner)
{
	// EVERYTHING THE SUMMONER COMMANDS, WHICH LEAVES OUT THE DEAD, as `TyrantsMinionOf` asks.
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Summoner))
	{
		ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
		if (IsValid(Minion) && Minion->bIsWarhound)
		{
			return Minion;
		}
	}
	return nullptr;
}

ACataclysmMinion* ACataclysmMinion::SummonWarhound(AActor* Summoner)
{
	if (!IsValid(Summoner) || UCataclysmSkillEffects::IsDead(Summoner))
	{
		return nullptr;
	}
	const float Seconds = SummonerStat(Summoner, WarhoundSecondsStat);
	if (Seconds <= 0.0f)
	{
		return nullptr;
	}

	// A NEW ONE EVERY TIME, BESIDE ANY STANDING, since issue #2787: the owner's ruling of 2026-11-20 removed every count
	// cap on what reserves the class resource, which replaced Q3's "at most one" and its refresh. Its reserve is the
	// limit.

	// AND THE POOL MUST HOLD ITS RESERVE, issue #2787: when it cannot, none is summoned.
	const float Reserve = UCataclysmCommand::ReserveFor(Summoner, WarhoundFervourReserve, TagsOfType(WarhoundTypeName));
	if (!UCataclysmCommand::HasRoomToReserve(Summoner, Reserve))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("%s has no room in its pool for a Warhound reserving %.0f Fervour, so none was summoned."),
			*Summoner->GetName(), Reserve);
		return nullptr;
	}

	// WHERE A RE-SUMMONED MINION APPEARS, in front of its summoner: a judgement, since the sentence names no place and
	// no minion has died where it could stand. Told no explosion radius, as no summon skill made it.
	const FVector Where = Summoner->GetActorLocation()
		+ Summoner->GetActorForwardVector() * UCataclysmSummonSkill::ResummonDistanceCm;
	ACataclysmMinion* Made = Spawn(Summoner, Where, Seconds, /*bBurns=*/false, FString(WarhoundTypeName));
	if (Made)
	{
		Made->bIsWarhound = true;
		UCataclysmCommand::HoldReserve(Summoner, Made, Reserve);
	}
	return Made;
}

ACataclysmMinion* ACataclysmMinion::RollForWarhoundOnHitTaken(AActor* Struck)
{
	if (!IsValid(Struck) || UCataclysmSkillEffects::IsDead(Struck))
	{
		return nullptr;
	}
	// A CHARACTER WITH NO SUCH ROW STOPS HERE, which is every character but a six-piece wearer.
	const float Chance = SummonerStat(Struck, WarhoundChanceStat);
	if (Chance <= 0.0f)
	{
		return nullptr;
	}

	// WITHIN A QUARTER OF A SECOND OF THE LAST SUMMON OR REFRESH, NO BLOW ROLLS (Q4).
	const UWorld* World = Struck->GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	if (const float* Last = WarhoundSummonedAt().Find(TWeakObjectPtr<AActor>(Struck)))
	{
		if (Now - *Last < WarhoundSummonCooldownSeconds)
		{
			return nullptr;
		}
	}

	// A CHANCE OF 100 OR MORE IS NOT ROLLED, and one below it is compared with the roll: a roll equal to the chance
	// fails. The shape of `RollDamageTypeImmunityOnHit`, the other "when you take damage, a 10% chance" row.
	if (Chance < 100.0f)
	{
		const float Pinned = CVarWarhoundRoll.GetValueOnAnyThread();
		const float Roll = Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f);
		if (Roll >= Chance)
		{
			return nullptr;
		}
	}

	ACataclysmMinion* Made = SummonWarhound(Struck);
	if (Made)
	{
		for (auto It = WarhoundSummonedAt().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		WarhoundSummonedAt().Add(TWeakObjectPtr<AActor>(Struck), Now);
	}
	return Made;
}

float ACataclysmMinion::WarhoundBlow() const
{
	if (!bIsWarhound)
	{
		return 0.0f;
	}
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	if (!Theirs)
	{
		return 0.0f;
	}
	// THE SUMMONER'S ARMOUR, ASKED AS THE ARMOUR NOVA AND THE GROUND POUND ASK IT: the stat with every row on it, the
	// attribute as the fallback. Read at each blow, so a change of gear moves the next hit.
	const UCataclysmCombatAttributeSet* Combat = Theirs->GetSet<UCataclysmCombatAttributeSet>();
	const float Armour = Theirs->StatForSkill(FName(TEXT("armor")), FGameplayTagContainer(),
		Combat ? Combat->GetArmor() : 0.0f);
	return FMath::Max(0.0f, Armour) * SummonerStat(Summoner, WarhoundArmourPercentStat) / 100.0f;
}

// ==========================================================================
// A minion its row tells to taunt: `Taunts=1`. Issue #2885, the Death Crossbow
// draft's C3, approved by the owner on 2026-11-24; the header carries it.
// ==========================================================================

int32 ACataclysmMinion::BeginTaunting(float RadiusCm, float EverySeconds)
{
	if (RadiusCm <= 0.0f)
	{
		return 0;
	}
	TauntRadiusCm = RadiusCm;
	TauntEverySeconds = EverySeconds > 0.0f ? EverySeconds : RowTauntEverySeconds;

	// THE FIRST BEAT IS AS IT APPEARS: "when they rise and once a second after".
	LastTauntBeatAtSeconds = -1.0f;
	return RowTauntStep(this);
}

int32 ACataclysmMinion::RowTauntStep(AActor* Character)
{
	ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Character);
	const UWorld* World = Minion ? Minion->GetWorld() : nullptr;
	if (!Minion || !World || Minion->TauntRadiusCm <= 0.0f || UCataclysmSkillEffects::IsDead(Minion))
	{
		return 0;
	}

	// DUE: never beaten, or a whole beat since the last, less the allowance for a regeneration step that comes a hair
	// early, which is Brute's Heart's taunt aura's own allowance.
	const float Now = static_cast<float>(World->GetTimeSeconds());
	if (Minion->LastTauntBeatAtSeconds >= 0.0f
		&& Now + UCataclysmTauntAura::BeatAllowanceSeconds < Minion->LastTauntBeatAtSeconds + Minion->TauntEverySeconds)
	{
		return 0;
	}
	Minion->LastTauntBeatAtSeconds = Now;

	// EVERY ENEMY OF THE MINION WITHIN THE ROW'S RADIUS OF IT, the search every nearby action makes, TAUNTED BY THE
	// MINION. `ApplyTaunt` refuses a boss, an enemy another taunter holds, the health ceiling of the minion's commander
	// and the rest, and notes crowd control on whoever the act belongs to for each that lands.
	int32 Landed = 0;
	for (AActor* Enemy :
		 UCataclysmTargeting::FindEnemiesInSphere(World, Minion, Minion->GetActorLocation(), Minion->TauntRadiusCm))
	{
		Landed += UCataclysmTaunt::ApplyTaunt(Minion, Enemy, RowTauntSeconds) ? 1 : 0;
	}
	Minion->TauntsLanded += Landed;
	return Landed;
}

// ==========================================================================
// Tyrant's Chains, ten-piece. The coordinating session's ruling #7 of
// 2026-10-17 and its rulings T1-T7 of 2026-10-18; the header carries them.
// ==========================================================================

const TCHAR* ACataclysmMinion::TyrantsMinionCastsUltimateEverySecondsStat =
	TEXT("tyrants_minion_casts_ultimate_every_seconds");

float ACataclysmMinion::TyrantsUltimateSecondsBetweenCasts() const
{
	// OFF THE COMMANDER WITH NO TAGS, as the six-piece's seconds are read. Nought for every minion that is not one.
	return bIsTyrantsMinion ? SummonerStat(Summoner, TyrantsMinionCastsUltimateEverySecondsStat) : 0.0f;
}

bool ACataclysmMinion::TyrantsMinionStep(AActor* Character)
{
	ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Character);
	if (!Minion || !Minion->bIsTyrantsMinion || UCataclysmSkillEffects::IsDead(Minion))
	{
		return false;
	}
	const float Seconds = Minion->TyrantsUltimateSecondsBetweenCasts();
	if (Seconds <= 0.0f)
	{
		return false;
	}
	const float Age = Minion->GetGameTimeSinceCreation();

	// THE KEYED SKILL GADGET'S CLOCK (T6): AFTER THE FIRST CAST, NOTHING UNTIL THE ROW'S SECONDS HAVE RUN since the
	// last that started, read again each step so a row put on or taken off moves the next cast. With the same
	// thousandth of a second of allowance, for a world time added up in floating point. A step that casts nothing
	// moves nothing and waits.
	if (Minion->bTyrantsUltimateHasCast
		&& Age - Minion->LastTyrantsUltimateCastAtAgeSeconds < Seconds - SkillGadgetClockAllowanceSeconds)
	{
		return false;
	}
	if (!Minion->CastPlayersUltimateFromHere())
	{
		return false;
	}
	Minion->bTyrantsUltimateHasCast = true;
	Minion->LastTyrantsUltimateCastAtAgeSeconds = Age;
	return true;
}

bool ACataclysmMinion::CastPlayersUltimateFromHere()
{
	// A TYRANT'S MINION, STANDING AND ABLE TO ACT, OF A COMMANDER STILL HERE AND ALIVE, HOLDING THE STAT (T7).
	AActor* const Player = Summoner.Get();
	if (!bIsTyrantsMinion || UCataclysmSkillEffects::IsDead(this) || UCataclysmSkillEffects::CannotAct(this)
		|| !IsValid(Player) || UCataclysmSkillEffects::IsDead(Player) || TyrantsUltimateSecondsBetweenCasts() <= 0.0f)
	{
		return false;
	}

	// WHAT THE COMMANDER HOLDS IN THE ULTIMATE SLOT NOW (T2), as `SkillGadgetsSkill` reads a slot, REFUSED AS A SKILL
	// GADGET REFUSES (T2). NOT ASKED WHETHER THE SLOT IS CONVERTED: a converted Ultimate is still cast (T3).
	// THE SKILL MADE FOR THE ULTIMATE SLOT, ON WHICHEVER KEY IT SITS, since issue #837 layer 3: "An Ultimate on the
	// Heavy key is still an Ultimate in every rule" (O1, 2026-10-25).
	const UCataclysmWeaponSlotsComponent* Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	const FCataclysmWeaponSkill* Held = Slots
		? Slots->GetAvailableSkills().FindByPredicate([](const FCataclysmWeaponSkill& Skill)
			  { return UCataclysmWeaponSkills::DesignedSlotOf(Skill) == ECataclysmAbilitySlot::Ultimate; })
		: nullptr;
	if (!Held || !SkillGadgetMayCast(*Held))
	{
		return false;
	}

	// THE COMMANDER'S OWN ROW AS IT STANDS, WITH NO TAG ADDED (T1), so it is priced at the commander's numbers and no
	// gadget or minion row reaches it; this minion is no skill gadget, so `SkillGadgetCasting` answers null for it.
	// AIMED BY THE SKILL'S OWN REACH (T5) and started from here by the skill gadget's own path (T4, T5, #7).
	const FCataclysmWeaponSkill Skill = AsThisGadgetCasts(*Held);
	if (!StartPlayersSkillFromHere(Player, Skill, SkillGadgetReachCm(*Held)))
	{
		return false;
	}
	++TyrantsUltimateCastsMade;
	return true;
}

bool ACataclysmMinion::StartPlayersSkillFromHere(AActor* Player, const FCataclysmWeaponSkill& Skill, float SkillReachCm,
												  AActor* AimedAt, const FVector* CastFromPlace, float ShotDamageMultiplier,
												  const FVector* Facing)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (!Theirs)
	{
		return false;
	}

	// FROM A PLACE A SKILL TRAP NAMES, OR FROM HERE (ruled 2026-10-19, M5). The 8 m below is measured from this minion
	// either way, so a support trap's self buff reaches the player standing within 8 m of the trap (T7).
	const FVector Here = GetActorLocation();
	const FVector From = CastFromPlace ? *CastFromPlace : Here;
	FVector Aim = From;
	// THE ENEMY THIS CAST AIMS AT, for the bolted attacks after it (V5c): none for a self buff or a place.
	LastSkillStartedAt = nullptr;
	if (Skill.Shape == ECataclysmSkillShape::SelfBuff)
	{
		// THE SELF BUFF IS THE PLAYER'S, AND ONLY WITHIN 8 M OF THIS MINION (S13; T4 for a Tyrant's Minion). Its enemy
		// areas are measured from where it is cast. NOT WHILE ONE THIS MINION GRANTED STILL
		// RUNS: a second running copy would add a second "more" to the player, which the player's own press could
		// never do.
		if (!MayGiveTheBuff(Player, *Theirs, Skill))
		{
			return false;
		}
	}
	else if (IsValid(AimedAt))
	{
		LastSkillStartedAt = AimedAt;
		// A SKILL TRAP'S TRIGGERING ENEMY (T13), aimed at whatever the skill's reach: the trap has chosen it.
		Aim = AimedAt->GetActorLocation();
	}
	else if (CastFromPlace)
	{
		// A SKILL TRAP SET OFF WITH NO ENEMY NEAR CASTS AT ITS OWN PLACE (T11).
		Aim = From;
	}
	else
	{
		// THE NEAREST LIVING ENEMY WITHIN THE SKILL'S OWN REACH OF THIS MINION (S4; T5), by the brain's measure along
		// the floor, as `HostilesWithinReach` takes it for the type's reach.
		if (SkillReachCm <= 0.0f)
		{
			return false;
		}
		// OR, FOR A SKILL GADGET WHOSE PLAYER HOLDS "Your gadgets prioritize the highest HP enemy within their range
		// instead of the nearest", THE ONE HOLDING THE MOST HEALTH NOW WITHIN THAT SAME REACH (stack 2, item 4; S9).
		// Null without the row, and null for anything that is not a gadget, a Tyrant's Minion included; then the
		// nearest.
		//
		// ONLY ONE NO WALL HIDES, for a skill that strikes one enemy in turn: its strikes pass over the others, and a cast at
		// one of those would spend the device's wait on nobody. See `UCataclysmStrikeSkill::WhoseTurnItIs`.
		AActor* const Target = EnemyToCastAt(SkillReachCm, Skill.Params.bStrikesOneInTurn);
		if (!Target)
		{
			return false;
		}
		LastSkillStartedAt = Target;
		Aim = Target->GetActorLocation();
	}

	// GRANTED TO THE PLAYER, FREE, FROM HERE, AT THE WHOLE OF ITS DAMAGE, CAST BY THIS MINION (S1; #7). OR AT A TRAP ROW'S
	// "MORE" ON THE WHOLE OF THIS ONE CAST (traps layer 6, J6), the share every damage path of a use reads.
	return UCataclysmTriggeredSkill::Trigger(Player, Skill, Aim, /*DamageShare=*/ShotDamageMultiplier, /*bPaysCost=*/false,
											 &From, /*CastBy=*/this, /*RadiusShare=*/1.0f, /*LaterBlowOf=*/nullptr, Facing);
}

void ACataclysmMinion::ReachAtLeast(FCataclysmWeaponSkill& Skill, float ReachCm)
{
	if (Skill.Shape == ECataclysmSkillShape::Strike && Skill.Params.StrikeLineCm <= 0.0f)
	{
		Skill.Params.LeastReachCm = FMath::Max(Skill.Params.LeastReachCm, ReachCm + ReachAllowanceCm);
	}
}

// ==========================================================================
// The skill trap. Ruled 2026-10-19 (T1-T19); the header carries the rulings.
// ==========================================================================

const TCHAR* ACataclysmMinion::SkillTrapTypeName = TEXT("SkillTrap");
const TCHAR* ACataclysmMinion::TrapArmingSpeedStat = TEXT("trap_arming_speed");
const TCHAR* ACataclysmMinion::TrapTriggerRadiusStat = TEXT("trap_trigger_radius");
const TCHAR* ACataclysmMinion::TrapArmingSecondsAddedStat = TEXT("trap_arming_seconds_added");

namespace
{
	/** The player's own increases of `Stat` for a trap of `TrapTags`, or nought. Floored at nought. */
	float SkillTrapIncreasesOf(const AActor* Player, const TCHAR* Stat, const FGameplayTagContainer& TrapTags)
	{
		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
		return Theirs ? FMath::Max(0.0f, Theirs->IncreasesForStat(FName(Stat), TrapTags)) : 0.0f;
	}

	/** The player's own figure of `Stat` for a trap of `TrapTags`, through the pipeline, or nought. Floored at nought. */
	float SkillTrapTimingFigureOf(const AActor* Player, const TCHAR* Stat, const FGameplayTagContainer& TrapTags)
	{
		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
		return Theirs ? FMath::Max(0.0f, Theirs->StatForSkill(FName(Stat), TrapTags, /*Fallback=*/0.0f)) : 0.0f;
	}
}

const TCHAR* ACataclysmMinion::TrapBlastGrowsMetresPerSecondStat = TEXT("trap_blast_grows_metres_per_second");

float ACataclysmMinion::TrapBlastGrowsCmPerSecondFor(const AActor* Player, const FGameplayTagContainer& SkillTags)
{
	// WITH THE SKILL'S OWN TAGS, not the trap's: the row names Impaler. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	return Theirs
		? FMath::Max(0.0f, Theirs->StatForSkill(FName(TrapBlastGrowsMetresPerSecondStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

float ACataclysmMinion::SecondsWaitedArmed() const
{
	// `SkillTrapArmsAtAgeSeconds` IS THE AGE IT WAS ARMED AT once it is armed, on every path that arms a trap.
	return IsSkillTrap() && bSkillTrapArmed
		? FMath::Max(0.0f, GetGameTimeSinceCreation() - SkillTrapArmsAtAgeSeconds)
		: 0.0f;
}

float ACataclysmMinion::GrownBlastRadiusCm(float RadiusCm, const FGameplayTagContainer& SkillTags) const
{
	const float CmPerSecond = TrapBlastGrowsCmPerSecondFor(Summoner.Get(), SkillTags);
	if (CmPerSecond <= 0.0f || RadiusCm <= 0.0f)
	{
		return RadiusCm;
	}
	// NEVER SMALLER THAN THE SKILL'S OWN, for a skill whose circle is already past the most a row grows one to.
	return FMath::Max(RadiusCm, FMath::Min(TrapBlastGrowsToCm, RadiusCm + CmPerSecond * SecondsWaitedArmed()));
}

float ACataclysmMinion::SkillTrapArmingSecondsFor(const AActor* Player, const FGameplayTagContainer& TrapTags,
												  const ACataclysmMinion* Self)
{
	// FASTER IS A RATE, so the seconds are divided by one plus the increases, as "Gadgets fire 20%-40% faster" divides a
	// gadget's clock. 60% faster arms in 1/1.6 of a second. DELAYED FUSE'S EXTRA SECOND IS ADDED FIRST (ruled), so
	// arming speed shortens the whole delay: with Hair Trigger's 100% beside it a trap arms in (1 + 1) / 2 of a second, and
	// in half a second with Hair Trigger alone (the owner's approval of 2026-12-21; until then Hair Trigger armed it at once).
	// A W8 TRAP STARTS FROM ITS ROW'S OWN `ArmingSeconds` WHEN IT STATES ONE (issue #2972, slice WS3), changed by every
	// figure below as the machinery's second is: Proximity Mine's 0.5 s, Gut Wire's nought.
	const float Stated = (Self && Self->bSkillTrapCastsItsOwnRow && Self->SkillTrapOwnRow.Params.TrapArmingSeconds >= 0.0f)
		? Self->SkillTrapOwnRow.Params.TrapArmingSeconds
		: SkillTrapArmSeconds;
	return (Stated + SkillTrapTimingFigureOf(Player, TrapArmingSecondsAddedStat, TrapTags))
		/ (1.0f + SkillTrapIncreasesOf(Player, TrapArmingSpeedStat, TrapTags));
}

void ACataclysmMinion::BeginSkillTrapArming(float Seconds)
{
	UWorld* const World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(SkillTrapArmingTimer);
	}
	SkillTrapArmsAtAgeSeconds = GetGameTimeSinceCreation() + FMath::Max(0.0f, Seconds);
	bSkillTrapArmed = Seconds <= 0.0f;
	ShowSkillTrapTint();
	// ARMED NOW, AND SAID SO (V4a, 2026-11-25): an arming time of nought is an arming.
	if (bSkillTrapArmed)
	{
		AnnounceTrapArmed();
	}
	if (!World)
	{
		return;
	}
	if (Seconds > 0.0f)
	{
		World->GetTimerManager().SetTimer(SkillTrapArmingTimer, this, &ACataclysmMinion::SkillTrapArmingTimeReached,
										  Seconds, /*bLoop=*/false);
	}
	else
	{
		SkillTrapArmingTimer =
			World->GetTimerManager().SetTimerForNextTick(this, &ACataclysmMinion::SkillTrapArmingTimeReached);
	}
}

void ACataclysmMinion::SkillTrapArmingTimeReached()
{
	if (!IsSkillTrap() || IsActorBeingDestroyed())
	{
		return;
	}
	// THE TIMER IS THE ARMING TIME, so it arms the trap rather than asking the age again, which a world clock added up in
	// floating point could leave a hair short. Then the step, as on any quarter second: an enemy within the radius sets
	// it off now.
	if (!bSkillTrapArmed)
	{
		bSkillTrapArmed = true;
		SkillTrapArmsAtAgeSeconds = FMath::Min(SkillTrapArmsAtAgeSeconds, GetGameTimeSinceCreation());
		ShowSkillTrapTint();
		AnnounceTrapArmed();
	}
	StepSkillTrap();
}

void ACataclysmMinion::AnnounceTrapArmed()
{
	AActor* const Player = Summoner.Get();
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (!Theirs || !IsTrap() || IsActorBeingDestroyed())
	{
		return;
	}
	if (Theirs->IsActingOnAnEvent())
	{
		if (UWorld* const World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick(
				FTimerDelegate::CreateWeakLambda(this, [this]() { AnnounceTrapArmed(); }));
		}
		return;
	}
	const FGameplayTagContainer TrapTags = TypeTags;
	Theirs->ActOnEvent(FName(TEXT("trap_armed")), &TrapTags, /*EventAmount=*/0.0f, /*bLanded=*/true, this);
}

float ACataclysmMinion::SkillTrapTriggerRadiusCmFor(const AActor* Player, const FGameplayTagContainer& TrapTags,
													 float BaseCm)
{
	// "INCREASED TRIGGER RADIUS" IS A SIZE, so the radius is multiplied by one plus the increases. NOT the type row's
	// reach, which `Spawn` lengthens by "Gadgets have 20%-40% increased attack range" because a trap carries
	// `Type.Deployable`: the radius is the constant of T2 and this stat alone.
	//
	// ASKED THROUGH `MultiplierForStatAgainst`, `(1 + increases) * more` with `1 + increases` floored at nought, so a net
	// reduction would shrink the radius. No row reduces it or states a "more" of it: the one that did, Overwhelming
	// Presence's "trap trigger radius is doubled", went with the owner's approval of 2026-12-21.
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	// AND FROM `BaseCm`, the constant of T2 for every trap but a W8 trap stating its row's own radius (issue #2972).
	return BaseCm
		* (Theirs ? Theirs->MultiplierForStatAgainst(FName(TrapTriggerRadiusStat), TrapTags, /*Target=*/nullptr) : 1.0f);
}

float ACataclysmMinion::SkillTrapBaseTriggerRadiusCm() const
{
	return bSkillTrapCastsItsOwnRow && SkillTrapOwnRow.Params.TrapTriggerRadiusCm > 0.0f
		? SkillTrapOwnRow.Params.TrapTriggerRadiusCm
		: SkillTrapTriggerRadiusCm;
}

bool ACataclysmMinion::SkillTrapStillCasts(const UCataclysmAbilitySystemComponent* Theirs) const
{
	// A W8 TRAP CASTS THE ROW IT HOLDS, which no conversion of a slot gave it, so taking a conversion off leaves it as it
	// is (issue #2972). A converted slot's trap waits while its slot is no longer converted, as it always has.
	return bSkillTrapCastsItsOwnRow || (Theirs && Theirs->SlotIsASkillTrap(SkillTrapSlot));
}

bool ACataclysmMinion::RowTrapCastsFromItsEnemy(const FCataclysmWeaponSkill& Row,
												 const UCataclysmAbilitySystemComponent* Owner)
{
	if (Row.Shape == ECataclysmSkillShape::Projectile)
	{
		return false;
	}

	// A ROW THAT PULLS OR DRAGS CASTS FROM THE TRAP, NOT FROM ITS ENEMY. The coordinating session's ruling of
	// 2026-11-28, under the owner's "Yes, make them distinct (Rec.)", for Snare Line's "the whip lashes out, drags it
	// back to the trap and holds it there". WHY, found by reading: `TriggerSkillTrap` hands the triggering enemy's place
	// to `StartPlayersSkillFromHere` as `CastFromPlace` when this answers true; that becomes the cast's
	// `FreeRepeatOrigin`; and a pull goes toward `FreeRepeatOrigin` (`UCataclysmSkillTemplate::ApplyForcedMovementTo`
	// to `UCataclysmSkillEffects::ApplyPullFrom`, the ruling of 2026-10-14 "a gadget's copy hauls its catch to the
	// gadget"). So a Strike trap centred on its enemy would pull that enemy toward itself, a pull of no length. Answered
	// false, `CastFromPlace` is null, the cast is made from the trap's own place, and the existing pull hauls its catch
	// to the trap; the strike is then centred on the trap, so its radius must reach the enemy that set it off.
	// READ AS `ApplyForcedMovementTo` READS IT: `ForcedMovement` is a comma list, each entry trimmed and compared with
	// "Pull" or "Drag" ignoring case. NO OTHER ROW IS CHANGED: no other W8 row states a pull or a drag (Impaler, Gut
	// Wire and Proximity Mine pin or hold nothing), and a Projectile casts from the trap already.
	// AND THE PULL OR DRAG A ROW OF THE OWNER'S GIVES IT, asked now (issue #3098): the trap holds the skill's parameters as
	// stamped, and a row the player holds when it goes off is what decides where it casts from.
	TArray<FString> Named;
	UCataclysmShapeParamRows::ParamsFor(Row.Params, Row.Shape, Row.Tags, Owner)
		.ForcedMovement.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
	for (const FString& One : Named)
	{
		const FString Verb = One.TrimStartAndEnd();
		if (Verb.Equals(TEXT("Pull"), ESearchCase::IgnoreCase) || Verb.Equals(TEXT("Drag"), ESearchCase::IgnoreCase))
		{
			return false;
		}
	}
	return true;
}

TArray<ACataclysmMinion*> ACataclysmMinion::SkillTrapsOf(const AActor* Player)
{
	TArray<ACataclysmMinion*> Traps;
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Player))
	{
		ACataclysmMinion* AsTrap = Cast<ACataclysmMinion>(Follower);
		if (IsValid(AsTrap) && !AsTrap->IsActorBeingDestroyed() && AsTrap->IsSkillTrap())
		{
			Traps.Add(AsTrap);
		}
	}
	Traps.Sort([](const ACataclysmMinion& Left, const ACataclysmMinion& Right)
	{
		return Left.SpawnOrder < Right.SpawnOrder;
	});
	return Traps;
}

float ACataclysmMinion::SkillTrapReserveFor(const AActor* Player, ECataclysmAbilitySlot Slot)
{
	// AS A SKILL GADGET'S: the slot skill's level on the stated figure, then the commander's reductions. Issue #2802.
	const float Stated =
		SkillTrapFervourReserve * static_cast<float>(UCataclysmSkillLevels::CostFactorOfSlot(Player, Slot));
	return UCataclysmCommand::ReserveFor(Player, Stated, TagsOfType(SkillTrapTypeName));
}

const TCHAR* ACataclysmMinion::TrapCreepMetresPerSecondStat = TEXT("trap_creep_metres_per_second");
const TCHAR* ACataclysmMinion::TrapCreepReachMetresStat = TEXT("trap_creep_reach_metres");
const TCHAR* ACataclysmMinion::DeviceWireReachMetresStat = TEXT("device_wire_reach_metres");
const TCHAR* ACataclysmMinion::DeviceWirePinSecondsStat = TEXT("device_wire_pin_seconds");
const TCHAR* ACataclysmMinion::DeviceWireRepinSecondsStat = TEXT("device_wire_repin_seconds");
const TCHAR* ACataclysmMinion::GadgetFollowWithinMetresStat = TEXT("gadget_follow_within_metres");
const TCHAR* ACataclysmMinion::GadgetBoltReachMetresStat = TEXT("gadget_bolt_reach_metres");
const TCHAR* ACataclysmMinion::BoltedMorePercentPerGadgetStat = TEXT("bolted_more_percent_per_gadget");

namespace
{
	// A PLAYER'S FLAT DEVICE FIGURE, never below nought: Creeping Mines' two (V5a), Cat's Cradle's three (V5b2) and
	// Walking Arsenal's reach (V5b3).
	float CataclysmTrapCreepFigure(const AActor* Player, const TCHAR* Stat)
	{
		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
		return Theirs ? FMath::Max(0.0f, Theirs->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f)) : 0.0f;
	}
}

float ACataclysmMinion::TrapCreepCmPerSecondFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, TrapCreepMetresPerSecondStat) * 100.0f;
}

float ACataclysmMinion::TrapCreepReachCmFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, TrapCreepReachMetresStat) * 100.0f;
}

float ACataclysmMinion::DeviceWireReachCmFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, DeviceWireReachMetresStat) * 100.0f;
}

float ACataclysmMinion::DeviceWirePinSecondsFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, DeviceWirePinSecondsStat);
}

float ACataclysmMinion::DeviceWireRepinSecondsFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, DeviceWireRepinSecondsStat);
}

float ACataclysmMinion::GadgetFollowWithinCmFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, GadgetFollowWithinMetresStat) * 100.0f;
}

bool ACataclysmMinion::FollowsItsSummoner() const
{
	const AActor* const Player = Summoner.Get();
	return IsGadget() && IsValid(Player) && GadgetFollowWithinCmFor(Player) > 0.0f;
}

float ACataclysmMinion::GadgetBoltReachCmFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, GadgetBoltReachMetresStat) * 100.0f;
}

float ACataclysmMinion::BoltedMorePercentPerGadgetFor(const AActor* Player)
{
	return CataclysmTrapCreepFigure(Player, BoltedMorePercentPerGadgetStat);
}

float ACataclysmMinion::BoltedMoreMultiplier() const
{
	return GadgetsBoltedIn > 1
		? 1.0f + BoltedMorePercentPerGadgetFor(Summoner.Get()) / 100.0f * static_cast<float>(GadgetsBoltedIn)
		: 1.0f;
}

void ACataclysmMinion::AbsorbGadget(ACataclysmMinion* Absorbed)
{
	if (!IsValid(Absorbed) || Absorbed == this || Absorbed->IsActorBeingDestroyed())
	{
		return;
	}
	// ITS OWN ATTACKS, KEYED BY WHAT IT DID (BT3): the slot it cast, and its brain's blow when it has a figure.
	if (Absorbed->SkillGadgetSlot != ECataclysmAbilitySlot::None)
	{
		BoltedAttacks.Add({Absorbed->SkillGadgetSlot, 0.0f, 0.0f, {}});
	}
	if (Absorbed->OwnDamagePerHit > 0.0f)
	{
		BoltedAttacks.Add({ECataclysmAbilitySlot::None, Absorbed->OwnDamagePerHit, Absorbed->PinSecondsItsBlowsLay,
						   Absorbed->DamageOverTimeTagsItsBlowsLay});
	}
	// AND WHAT IT HELD ALREADY, so a bolted gadget bolted onto another brings its whole list.
	BoltedAttacks.Append(Absorbed->BoltedAttacks);
	GadgetsBoltedIn += Absorbed->GadgetsBoltedIn;

	// THE HEALTH ADDED TOGETHER (B1): the maximum first, so the current fits under it.
	UAbilitySystemComponent* Mine = GetAbilitySystemComponent();
	const UAbilitySystemComponent* Its = Absorbed->GetAbilitySystemComponent();
	if (Mine && Its)
	{
		const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
		const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
		Mine->SetNumericAttributeBase(Maximum, Mine->GetNumericAttribute(Maximum) + Its->GetNumericAttribute(Maximum));
		Mine->SetNumericAttributeBase(Health, Mine->GetNumericAttribute(Health) + Its->GetNumericAttribute(Health));
	}

	// BOTH RESERVES HELD HERE (BT4), released together when this one dies: a dead follower holds nothing. THE ABSORBED
	// ONE'S WHOLE RESERVE, ITS BASE AND ITS EXTRA, GOES INTO THIS ONE'S EXTRA (the Saboteur rework's slice (b),
	// 2026-12-03), so a later level change of this one's skill, which lowers only the base, cannot cut it. The known
	// limit, a judgement: the absorbed gadget's base is then held at the figure it had when bolted, and a later level
	// change does not lower it.
	ExtraReservedFervour += Absorbed->ReservedFervourInAll();
	Absorbed->ReservedFervour = 0.0f;
	Absorbed->ExtraReservedFervour = 0.0f;

	// WHAT THE RESERVES PAID FOR COUNTS ONCE, though both are held: "The damage from Overcharge and the attack speed from
	// Overclock count only once" (line 25 of the Saboteur's changes, approved 2026-12-21). THE LARGER FIGURE STAYS, a
	// judgement, so bolting never lowers what the gadget standing had. Until then the two were added, so five bolted Bolt
	// Turrets, which fire five attacks already, fired each of them with five times Overcharge's damage as well. The HEALTH
	// Overcharge gave is added with the rest, above: the sentence adds health together.
	EmpoweredFervour = FMath::Max(EmpoweredFervour, Absorbed->EmpoweredFervour);
	OverclockFervourDrained = FMath::Max(OverclockFervourDrained, Absorbed->OverclockFervourDrained);

	// THE LATER OF THE TWO LIVES (BT4), so bolting never shortens one. Nought is "never expires".
	const float MyLife = GetLifeSpan();
	const float ItsLife = Absorbed->GetLifeSpan();
	if (MyLife > 0.0f)
	{
		SetLifeSpan(ItsLife <= 0.0f ? 0.0f : FMath::Max(MyLife, ItsLife));
	}

	UE_LOG(LogCataclysm, Log, TEXT("BOLTED TOGETHER: %s absorbed %s; %d gadgets in it, %d attacks held."), *GetName(),
		*Absorbed->GetName(), GadgetsBoltedIn, BoltedAttacks.Num());
	Absorbed->Destroy();
}

ACataclysmMinion* ACataclysmMinion::BoltOnPlacing(ACataclysmMinion* Placed)
{
	if (!IsValid(Placed) || !Placed->IsGadget())
	{
		return nullptr;
	}
	AActor* const Player = Placed->Summoner.Get();
	const float Reach = GadgetBoltReachCmFor(Player);
	if (Reach <= 0.0f)
	{
		return nullptr;
	}
	ACataclysmMinion* Nearest = nullptr;
	float NearestCm = 0.0f;
	const FVector At = Placed->GetActorLocation();
	for (ACataclysmMinion* Each : DevicesOf(Player))
	{
		if (Each == Placed || !Each->IsGadget())
		{
			continue;
		}
		const float Cm = FVector::Dist2D(Each->GetActorLocation(), At);
		if (Cm <= Reach && (!Nearest || Cm < NearestCm || (Cm == NearestCm && Each->SpawnOrder < Nearest->SpawnOrder)))
		{
			Nearest = Each;
			NearestCm = Cm;
		}
	}
	if (Nearest)
	{
		Nearest->AbsorbGadget(Placed);
	}
	return Nearest;
}

int32 ACataclysmMinion::BoltAfterMove(AActor* Player, const TArray<ACataclysmMinion*>& Moved)
{
	const float Reach = GadgetBoltReachCmFor(Player);
	if (Reach <= 0.0f)
	{
		return 0;
	}
	TArray<ACataclysmMinion*> Standing;
	int32 Absorbed = 0;
	for (ACataclysmMinion* Each : Moved)
	{
		if (!IsValid(Each) || Each->IsActorBeingDestroyed() || !Each->IsGadget())
		{
			continue;
		}
		ACataclysmMinion* Nearest = nullptr;
		float NearestCm = 0.0f;
		for (ACataclysmMinion* Survivor : Standing)
		{
			const float Cm = FVector::Dist2D(Survivor->GetActorLocation(), Each->GetActorLocation());
			if (Cm <= Reach && (!Nearest || Cm < NearestCm))
			{
				Nearest = Survivor;
				NearestCm = Cm;
			}
		}
		if (Nearest)
		{
			Nearest->AbsorbGadget(Each);
			++Absorbed;
		}
		else
		{
			Standing.Add(Each);
		}
	}
	return Absorbed;
}

int32 ACataclysmMinion::FireBoltedAttacksAt(AActor* Target, const FCataclysmVolleyRecords* OfAVolley)
{
	if (bFiringBoltedAttacks || BoltedAttacks.IsEmpty() || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target)
		|| UCataclysmSkillEffects::IsDead(this) || UCataclysmSkillEffects::CannotAct(this))
	{
		return 0;
	}
	TGuardValue<bool> Firing(bFiringBoltedAttacks, true);
	const float More = BoltedMoreMultiplier() * AskedShotMultiplier;
	const TArray<FBoltedAttack> Held = BoltedAttacks;
	int32 Fired = 0;
	for (int32 Index = 0; Index < Held.Num(); ++Index)
	{
		const FBoltedAttack& Each = Held[Index];
		if (!IsValid(Target) || UCataclysmSkillEffects::IsDead(Target) || UCataclysmSkillEffects::IsDead(this))
		{
			break;
		}
		if (Each.Slot != ECataclysmAbilitySlot::None)
		{
			// IN A VOLLEY, BY ITS OWN RECORD: the first of them is this gadget's own cast's.
			Fired += CastSlotSkillFromHere(
				Each.Slot, /*bEvenForADeadPlayer=*/false, Target, More,
				OfAVolley && OfAVolley->IsValidIndex(Index + 1) ? (*OfAVolley)[Index + 1] : nullptr) ? 1 : 0;
		}
		else if (Each.BlowFigure > 0.0f)
		{
			// THE BRAIN ATTACK, PRICED AS THIS GADGET'S OWN BLOW IS, WITH THE ABSORBED ONE'S FIGURE. `AttackTarget` applies
			// `BoltedMoreMultiplier` and `AskedShotMultiplier` itself (`BlowFiguresNow`).
			TGuardValue<float> Blow(OwnDamagePerHit, Each.BlowFigure);
			// AND WITH THE ABSORBED ONE'S PIN AND DAMAGE OVER TIME, or none, in place of this one's (2026-12-23).
			TGuardValue<float> Pin(PinSecondsItsBlowsLay, Each.PinSeconds);
			TGuardValue<TArray<FGameplayTag>> DamageOverTime(DamageOverTimeTagsItsBlowsLay, Each.DamageOverTimeTags);
			TGuardValue<bool> NotAHound(bIsWarhound, false);
			AttackTarget(Target);
			++Fired;
		}
	}
	return Fired;
}

void ACataclysmMinion::ChooseWhetherToFollow()
{
	// IT SETS OFF ONLY WHEN IT IS BEYOND THE REACH, as it always did, so a gadget the player put down within it stays
	// where it was put while the player stands. 2026-12-03, accepted by the coordinating session (A).
	const AActor* const Player = Summoner.Get();
	bWalkingToRingPlace = FollowsItsSummoner() && !IsActorBeingDestroyed()
		&& (bWalkingToRingPlace
			|| FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) > GadgetFollowWithinCmFor(Player));
	TickWhileItMoves();
}

bool ACataclysmMinion::WalkAfterSummoner(float Seconds)
{
	if (!bWalkingToRingPlace || !FollowsItsSummoner() || IsActorBeingDestroyed() || Seconds <= 0.0f
		|| UCataclysmSkillEffects::IsDead(this) || UCataclysmSkillEffects::CannotAct(this))
	{
		return false;
	}
	AActor* const Player = Summoner.Get();
	const float Within = GadgetFollowWithinCmFor(Player);
	// AT THE SPEED THE SUMMONER'S OTHER FOLLOWERS WALK (ruled A1): its walking speed now, times the share every commanded
	// creature walks at. `UCataclysmCommand::CommandedWalkSpeedCmPerSecond` itself answers nought for a gadget, which
	// stays where it is put, so the figure is taken from the summoner here.
	// THE SPEED BEFORE THE SKILL-USE SLOW, the coordinating session's ruling of 2026-12-06, so it does not slow down
	// each time the player swings (`ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCm`).
	const float Speed = ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCmOf(Player)
		* UCataclysmCommand::CommandedWalkSpeedShareOfCommander;
	if (Speed <= 0.0f)
	{
		return false;
	}
	const FVector Here = GetActorLocation();

	// IT WALKS TO ITS OWN PLACE ON THE RING, NOT STRAIGHT AT THE PLAYER. Straight at the player, every follower ended
	// at one point behind it, and a Cat's Cradle wire between two of them had next to no length to cross.
	const FVector Toward = GadgetRingPlaceFor(Player, Within) - Here;
	const float Left = Toward.Size2D();
	if (Left <= GadgetRingArriveWithinCm)
	{
		bWalkingToRingPlace = false;
		return false;
	}
	const float Step = FMath::Min(Speed * Seconds, Left);
	SetActorLocation(Here + Toward.GetSafeNormal2D() * Step);

	// AND STOOD ON THE FLOOR UNDER IT, searched for from the player's height: across the flat alone, a gadget kept the
	// height it was placed at, and following the player up a step or a slope left it inside the higher ground.
	StandGadgetOnTheFloor(this, Player->GetActorLocation().Z, /*bWalking=*/true);
	if (Left - Step <= GadgetRingArriveWithinCm)
	{
		bWalkingToRingPlace = false;
	}
	return true;
}

float ACataclysmMinion::GadgetRingRadiusCm(int32 Count, float CapCm)
{
	// 3 m / (2 sin(pi / N)) is the radius of the ring whose neighbours are 3 m apart; one gadget has no neighbour, and
	// the formula's division by nought there is not reached.
	const float ApartCm = Count >= 2
		? GadgetRingNeighbourGapCm / (2.0f * FMath::Sin(UE_PI / static_cast<float>(Count)))
		: 0.0f;
	const float Wanted = FMath::Max(GadgetRingSmallestRadiusCm, ApartCm);
	return CapCm > 0.0f ? FMath::Min(Wanted, CapCm) : Wanted;
}

FVector ACataclysmMinion::GadgetRingPlaceFor(const AActor* Player, float CapCm) const
{
	if (!IsValid(Player))
	{
		return GetActorLocation();
	}

	// GADGET k OF N, BY PLACING ORDER, AMONG THE PLAYER'S LIVING GADGETS. A trap never follows, so it takes no place.
	TArray<ACataclysmMinion*> Gadgets = DevicesOf(Player);
	Gadgets.RemoveAll([](const ACataclysmMinion* Each)
	{
		return !Each->IsGadget() || Each->IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(Each);
	});
	Gadgets.Sort([](const ACataclysmMinion& A, const ACataclysmMinion& B) { return A.SpawnOrder < B.SpawnOrder; });
	const int32 Count = FMath::Max(1, Gadgets.Num());
	const int32 Index = FMath::Max(0, Gadgets.IndexOfByKey(this));

	// AT A FIXED ANGLE IN THE WORLD, so the ring does not turn as the player turns.
	const float Radians = 2.0f * UE_PI * static_cast<float>(Index) / static_cast<float>(Count);
	const FVector Direction(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f);
	const FVector Centre = Player->GetActorLocation();
	const float RadiusCm = GadgetRingRadiusCm(Count, CapCm);

	// DRAWN BACK FROM A WALL, to the player's side of it, by a trace on world-static geometry from the player at the
	// player's height (B, accepted 2026-12-03). The worlds the tests build have no navigation mesh to project onto.
	float ClearCm = RadiusCm;
	if (UWorld* World = GetWorld())
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmGadgetRingPlace), /*bTraceComplex=*/false, this);
		Params.AddIgnoredActor(Player);
		if (World->LineTraceSingleByObjectType(Hit, Centre, Centre + Direction * RadiusCm,
											   FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			const float Radius = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f;
			ClearCm = FMath::Max(0.0f, Hit.Distance - Radius);
		}
	}
	FVector Place = Centre + Direction * ClearCm;
	Place.Z = GetActorLocation().Z;
	return Place;
}

bool ACataclysmMinion::StandGadgetOnTheFloor(ACataclysmMinion* Gadget, float SearchFromZ, bool bWalking)
{
	if (!IsValid(Gadget) || !Gadget->IsGadget() || !Gadget->GetCapsuleComponent())
	{
		return false;
	}
	FVector At = Gadget->GetActorLocation();
	float SurfaceZ = At.Z;
	if (!CataclysmEffectPlacement::FloorSurfaceUnder(Gadget->GetWorld(), FVector(At.X, At.Y, SearchFromZ), SurfaceZ))
	{
		return false;
	}
	// ITS CAPSULE'S BOTTOM ON THE SURFACE: the actor's location is the capsule's centre.
	const float StandingZ = SurfaceZ + Gadget->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (FMath::IsNearlyEqual(At.Z, StandingZ, 0.1f))
	{
		return false;
	}
	At.Z = StandingZ;
	Gadget->SetActorLocation(At, /*bSweep=*/false, nullptr, bWalking ? ETeleportType::None : ETeleportType::TeleportPhysics);
	return true;
}

void ACataclysmMinion::ChooseWhatToCreepTo()
{
	CreepsTo.Reset();
	CreepsToGround.Reset();
	// WHATEVER IS CHOSEN BELOW, it ticks for as long as there is something to creep to.
	ON_SCOPE_EXIT { TickWhileItMoves(); };
	// A WORN TRAP GOES WHERE ITS WEARER GOES and nowhere else.
	if (!IsTrap() || IsWorn() || IsActorBeingDestroyed() || (IsSkillTrap() && !bSkillTrapArmed))
	{
		return;
	}
	AActor* const Player = Summoner.Get();
	CreepCmPerSecond = TrapCreepCmPerSecondFor(Player);
	const float Reach = TrapCreepReachCmFor(Player);
	if (CreepCmPerSecond <= 0.0f || Reach <= 0.0f)
	{
		return;
	}
	// NOT WHILE AN ENEMY IS ALREADY WITHIN ITS TRIGGER RADIUS: then it goes off rather than moves.
	const float Trigger =
		IsSkillTrap() ? SkillTrapTriggerRadiusCmFor(Player, TypeTags, SkillTrapBaseTriggerRadiusCm()) : ReachCm;
	if (!(IsSkillTrap() ? HostilesThatWouldSetItOff(Trigger) : HostilesWithin(Trigger)).IsEmpty())
	{
		return;
	}
	const TArray<AActor*> Near = HostilesWithin(Reach);
	if (Near.IsEmpty())
	{
		// IT MAY CROSS A TOWN'S DEPTH ON ITS WAY AND NEVER STANDS OVER IT: with nothing left to go to, the nearest ground.
		const FVector Stopped = GetActorLocation();
		const FVector Ground = UCataclysmMovement::NearestGround(GetWorld(), Stopped, 0.0f);
		if (!Ground.Equals(Stopped, 0.1))
		{
			CreepsToGround = Ground;
		}
		return;
	}
	CreepsTo = Near[0];
}

bool ACataclysmMinion::CreepTowardNearestEnemy(float Seconds)
{
	const AActor* const Enemy = CreepsTo.Get();
	if ((!Enemy && !CreepsToGround.IsSet()) || Seconds <= 0.0f || IsWorn() || IsActorBeingDestroyed()
		|| UCataclysmSkillEffects::IsDead(this))
	{
		return false;
	}
	const FVector Here = GetActorLocation();
	const FVector Toward = (Enemy ? Enemy->GetActorLocation() : CreepsToGround.GetValue()) - Here;
	const float Step = FMath::Min(CreepCmPerSecond * Seconds, static_cast<float>(Toward.Size2D()));
	if (Step <= 0.0f)
	{
		return false;
	}
	SetActorLocation(Here + Toward.GetSafeNormal2D() * Step);
	return true;
}

TArray<ACataclysmMinion*> ACataclysmMinion::DevicesOf(const AActor* Player)
{
	TArray<ACataclysmMinion*> Devices;
	const auto Consider = [&Devices](AActor* Follower)
	{
		ACataclysmMinion* Each = Cast<ACataclysmMinion>(Follower);
		if (IsValid(Each) && !Each->IsActorBeingDestroyed() && !UCataclysmSkillEffects::IsDead(Each)
			&& (Each->IsTrap() || Each->IsGadget()))
		{
			Devices.AddUnique(Each);
		}
	};
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Player))
	{
		Consider(Follower);
	}
	for (ACataclysmMinion* Trap : SkillTrapsOf(Player))
	{
		Consider(Trap);
	}
	return Devices;
}

namespace
{
	/** The skill `Player` holds on `Slot` now, or null for none. */
	const FCataclysmWeaponSkill* SkillHeldOn(const AActor* Player, ECataclysmAbilitySlot Slot)
	{
		const UCataclysmWeaponSlotsComponent* Slots =
			IsValid(Player) ? Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
		return Slots && Slot != ECataclysmAbilitySlot::None
			? Slots->GetAvailableSkills().FindByPredicate(
				  [Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; })
			: nullptr;
	}
}

TArray<ACataclysmMinion*> ACataclysmMinion::TrapsStandingOf(const AActor* Player)
{
	TArray<ACataclysmMinion*> Traps =
		DevicesOf(Player).FilterByPredicate([](const ACataclysmMinion* Each) { return Each->IsTrap(); });
	Traps.Sort([](const ACataclysmMinion& Left, const ACataclysmMinion& Right) { return Left.SpawnOrder < Right.SpawnOrder; });
	return Traps;
}

void ACataclysmMinion::FTrapRoom::ClearTheWay() const
{
	for (ACataclysmMinion* Each : Going)
	{
		if (IsValid(Each))
		{
			Each->Destroy();
		}
	}
}

ACataclysmMinion::FTrapRoom ACataclysmMinion::RoomForTraps(const AActor* Player, float Reserve, int32 TrapsPlaced,
														   const ACataclysmMinion* Beside)
{
	FTrapRoom Room;
	const TArray<ACataclysmMinion*> Standing = TrapsPlaced > 0 ? TrapsStandingOf(Player) : TArray<ACataclysmMinion*>();
	float Freed = 0.0f;

	// PRECISION PLACEMENT'S LIMIT FIRST, room or none: the oldest placed traps past what the new ones leave of it.
	const int32 MostActive = TrapsPlaced > 0 ? FMath::FloorToInt(TrapsMostActiveFor(Player)) : 0;
	if (MostActive > 0)
	{
		const TArray<ACataclysmMinion*> Placed = Standing.FilterByPredicate(
			[](const ACataclysmMinion* Each) { return !Each->bIsATrapCopy && !Each->IsScrapTrap(); });
		const int32 Kept = FMath::Max(0, MostActive - TrapsPlaced);
		for (int32 Index = 0; Index < Placed.Num() - Kept; ++Index)
		{
			Room.Going.Add(Placed[Index]);
			Freed += Placed[Index]->ReservedFervourInAll();
		}
	}
	Room.bFits = UCataclysmCommand::HasRoomToReserve(Player, Reserve, Freed);

	// THEN OVERWHELMING PRESENCE'S OLDEST, only for room still missing, and only if they make enough of it. PLANNED BEFORE
	// ANY OF THEM GOES, so a trap that cannot be placed takes nothing away.
	const float MorePercent = Room.bFits || TrapsPlaced <= 0 ? 0.0f : TrapReplacesOldestMorePercentFor(Player);
	if (MorePercent > 0.0f)
	{
		TArray<ACataclysmMinion*> Oldest;
		for (ACataclysmMinion* Each : Standing)
		{
			if (Each == Beside || Room.Going.Contains(Each) || Each->ReservedFervourInAll() <= 0.0f)
			{
				continue;
			}
			Oldest.Add(Each);
			Freed += Each->ReservedFervourInAll();
			if (UCataclysmCommand::HasRoomToReserve(Player, Reserve, Freed))
			{
				Room.Going.Append(Oldest);
				Room.MorePercent = MorePercent;
				Room.bFits = true;
				break;
			}
		}
	}
	return Room;
}

FCataclysmPlacedTrap ACataclysmMinion::WhatItCasts() const
{
	FCataclysmPlacedTrap Trap;
	Trap.Slot = SkillTrapSlot;
	Trap.bCastsItsOwnRow = bSkillTrapCastsItsOwnRow;
	Trap.bOwnRowIsALeftTrap = bSkillTrapOwnRowIsALeftTrap;
	Trap.OwnRow = SkillTrapOwnRow;
	Trap.Facing = SkillTrapFacing;
	return Trap;
}

void ACataclysmMinion::CastAs(const FCataclysmPlacedTrap& Trap)
{
	SkillTrapSlot = Trap.Slot;
	SkillTrapFacing = Trap.Facing;
	bSkillTrapCastsItsOwnRow = Trap.bCastsItsOwnRow;
	bSkillTrapOwnRowIsALeftTrap = Trap.bOwnRowIsALeftTrap;
	if (Trap.bCastsItsOwnRow)
	{
		// THE ROW, HELD WHOLE AND NEVER A TRAP AGAIN.
		SkillTrapOwnRow = Trap.OwnRow;
		SkillTrapOwnRow.Slot = Trap.Slot;
		SkillTrapOwnRow.Params.bPlacesTrap = false;
		// AND ITS OWN RECORD OF WHOM IT CUT, for a placed trap that is not used up (Gut Wire's WAR-DAG-H-2). HERE, so the
		// wire a press places, Scattershot's second and a copy are alike. NOT FOR A LEFT TRAP: Vanishing Trap's blades strike
		// only the enemy that sets them off, and their own row says how they stand.
		if (Trap.OwnRow.Params.bTrapStrikesEach && !Trap.bOwnRowIsALeftTrap)
		{
			StayForEachEnemyOnce();
		}
	}
}

bool ACataclysmMinion::CountsForScattershotAndCopies(const AActor* Player, const FCataclysmPlacedTrap& Trap)
{
	ECataclysmAbilitySlot MadeFor = Trap.Slot;
	if (Trap.bCastsItsOwnRow)
	{
		MadeFor = UCataclysmWeaponSkills::DesignedSlotOf(Trap.OwnRow);
	}
	else if (const FCataclysmWeaponSkill* Held = SkillHeldOn(Player, Trap.Slot))
	{
		MadeFor = UCataclysmWeaponSkills::DesignedSlotOf(*Held);
	}
	return MadeFor != ECataclysmAbilitySlot::None && MadeFor != ECataclysmAbilitySlot::Ultimate
		&& MadeFor != ECataclysmAbilitySlot::Movement;
}

bool ACataclysmMinion::ScattershotBringsASecondTrap(const AActor* Player, const ACataclysmMinion* Placed, FVector& OutWhere)
{
	const float Chance = ScattershotChanceFor(Player);
	if (Chance <= 0.0f || !IsValid(Placed) || TrapsMostActiveFor(Player) >= 1.0f
		|| !CountsForScattershotAndCopies(Player, Placed->WhatItCasts()))
	{
		return false;
	}
	const float Pinned = CVarScattershotRoll.GetValueOnAnyThread();
	if ((Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f)) >= Chance)
	{
		return false;
	}
	const float Radians = FMath::FRandRange(0.0f, 2.0f * UE_PI);
	const float Distance = FMath::FRandRange(ScattershotNearestCm, ScattershotFarthestCm);
	OutWhere = Placed->GetActorLocation() + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * Distance;
	return true;
}

void ACataclysmMinion::TellOfATrapPlaced(AActor* Player, const ACataclysmMinion* Placed, float ReserveOfOne)
{
	UCataclysmAbilitySystemComponent* const Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (!Theirs || !Placed)
	{
		return;
	}
	Theirs->NoteTrapsMaximumFervourCouldHold(ReserveOfOne);

	// AND WHICH TRAP IT WAS, for the copies of "the last trap you placed" (V4a, 2026-11-25). ONE THAT DOES NOT COUNT LEAVES
	// THE ONE BEFORE IT RECORDED (the owner's approval of 2026-12-21): it is that one a copy is made of.
	const FCataclysmPlacedTrap Trap = Placed->WhatItCasts();
	if (CountsForScattershotAndCopies(Player, Trap))
	{
		Theirs->NoteTrapPlaced(Trap);
	}

	// AND THE PLAYER IS TOLD, with the trap's tags, for a row on placing a trap (M2).
	const FGameplayTagContainer TrapTags = Placed->TypeTags;
	Theirs->ActOnEvent(FName(TEXT("trap_placed")), &TrapTags, /*EventAmount=*/0.0f, /*bLanded=*/true, Placed);
	// AND `device_placed`, BESIDE IT: placing a trap or a gadget, one event for either. The Saboteur's device
	// conditions, 2026-11-25 (the coordinating session's ruling), for Razor Instincts, "+3% evasion chance per point
	// for 3 seconds after placing a trap or gadget": one row on one event, so one placing grants one stack.
	Theirs->ActOnEvent(FName(TEXT("device_placed")), &TrapTags, /*EventAmount=*/0.0f, /*bLanded=*/true, Placed);

	// AND THE SABOTEUR'S FERVOUR FOR IT, after its reserve is held. Nought for every character without
	// `fervour_per_trap_placed`. Slice C, 2026-11-24.
	FCataclysmWarFervour::GainOnTrapPlaced(Theirs, TrapTags);
}

ACataclysmMinion* ACataclysmMinion::PlaceSkillTrapCopy(AActor* Player, const FCataclysmPlacedTrap& Of,
													   const FVector& Location, float Reserve, float LifetimeSeconds)
{
	if (!IsValid(Player) || LifetimeSeconds <= 0.0f || !CountsForScattershotAndCopies(Player, Of)
		|| !UCataclysmCommand::HasRoomToReserve(Player, Reserve))
	{
		return nullptr;
	}
	ACataclysmMinion* Placed =
		Spawn(Player, Location, LifetimeSeconds, /*bBurns=*/false, FString(SkillTrapTypeName));
	if (!Placed)
	{
		return nullptr;
	}
	if (Placed->TypeName != SkillTrapTypeName || !Placed->IsTrap())
	{
		Placed->Destroy();
		return nullptr;
	}
	// EXACTLY ITS SECONDS, whatever `Spawn` made of them (ruled W3).
	Placed->SetLifeSpan(LifetimeSeconds);
	Placed->bIsATrapCopy = true;
	Placed->CastAs(Of);
	UCataclysmCommand::HoldReserve(Player, Placed, Reserve);
	// ARMED AT ONCE, "an armed copy": an arming time of nought arms it now and says so.
	Placed->BeginSkillTrapArming(0.0f);
	return Placed;
}

namespace
{
	/** The way a trap points, along the floor: `Facing` when given one, or else the way its player faces. */
	FVector FlatFacingOfATrap(const AActor& Player, const FVector* Facing)
	{
		FVector Way = Facing ? *Facing : Player.GetActorForwardVector();
		Way.Z = 0.0f;
		return Way.IsNearlyZero() ? Player.GetActorForwardVector().GetSafeNormal2D() : Way.GetSafeNormal();
	}
}

ACataclysmMinion* ACataclysmMinion::PlaceSkillTrap(AActor* Player, ECataclysmAbilitySlot Slot, const FVector& Location,
												   const ACataclysmMinion* Beside, const FVector* Facing)
{
	if (!IsValid(Player) || Slot == ECataclysmAbilitySlot::None)
	{
		return nullptr;
	}

	// THE POOL MUST HOLD ITS RESERVE, issue #2787, AND THAT IS THE ONLY LIMIT ON HOW MANY STAND: the owner's ruling of
	// 2026-11-20 removed every count cap on what reserves the class resource, which replaced T6's five. When the pool
	// cannot hold it, nothing is placed, and the press pays nothing: `PressOfASkillTrapSlot` pays only for a trap placed.
	// PRECISION PLACEMENT AND OVERWHELMING PRESENCE take older traps away for it, as `RoomForTraps` says.
	const float Reserve = SkillTrapReserveFor(Player, Slot);
	const FTrapRoom Room = RoomForTraps(Player, Reserve, /*TrapsPlaced=*/1, Beside);
	// OR CALCULATED CHAOS: "Your traps can be placed even when your Fervour has no room to reserve them. Each trap
	// placed that way reserves nothing and drains 5 Fervour per second instead" (window 2, 2026-11-28). ONLY WHERE NO OLD
	// TRAP MAKES THE ROOM: the oldest go first (the owner's approval of 2026-12-21, line 2).
	const bool bUnreserved = !Room.bFits;
	if (bUnreserved && UnreservedTrapDrainPerSecondFor(Player) <= 0.0f)
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("%s has no room in its pool for a skill trap reserving %.0f Fervour, so none was placed."),
			*Player->GetName(), Reserve);
		return nullptr;
	}
	Room.ClearTheWay();

	// ITS 20 S (T4), lengthened by `Spawn` with the summoner's `minion_duration` rows naming its tags: "Traps last
	// 50%-100% longer before expiring". THE LIFESPAN IS THE EXPIRY: the engine destroys the actor, and no trigger runs.
	ACataclysmMinion* Placed =
		Spawn(Player, Location, SkillTrapSeconds, /*bBurns=*/false, FString(SkillTrapTypeName));
	if (!Placed)
	{
		return nullptr;
	}
	if (Placed->TypeName != SkillTrapTypeName || !Placed->IsTrap())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("The minion type '%s' is missing or is not a trap, so no skill trap was placed. Run "
				 "tools/generate_datatable_assets.py."), SkillTrapTypeName);
		Placed->Destroy();
		return nullptr;
	}

	// AND NO LIFE SPAN WHILE THE PLAYER HOLDS "Traps do not expire, they remain armed until triggered" (M2 (a)), as a
	// skill gadget has none: taken at placing, so a trap placed without it keeps its 20 s.
	if (SkillTrapsDoNotExpireFor(Player))
	{
		Placed->SetLifeSpan(0.0f);
	}
	Placed->SkillTrapSlot = Slot;
	Placed->SkillTrapFacing = FlatFacingOfATrap(*Player, Facing);
	// ARMED AT ITS EXACT TIME, by a timer (the C1 plan, ruled 2026-11-25).
	Placed->BeginSkillTrapArming(SkillTrapArmingSecondsFor(Player, Placed->TypeTags, Placed));
	// ITS RESERVE, and the spendable Fervour cut to what is left. NONE FOR A TRAP CALCULATED CHAOS PLACED.
	Placed->bSkillTrapUnreserved = bUnreserved;
	Placed->MadeRoomMorePercent = Room.MorePercent;
	if (!bUnreserved)
	{
		UCataclysmCommand::HoldReserve(Player, Placed, Reserve);
	}
	TellOfATrapPlaced(Player, Placed, Reserve);

	// AND SCATTERSHOT'S SECOND, PLACED AS THE FIRST WAS since 2026-12-21: it takes its room, raises its events, earns its
	// Fervour and is the last trap placed. Until then it was laid as a copy and none of that held for it.
	FVector Near = FVector::ZeroVector;
	if (!Beside && ScattershotBringsASecondTrap(Player, Placed, Near))
	{
		PlaceSkillTrap(Player, Slot, Near, /*Beside=*/Placed, Facing);
	}
	return Placed;
}

bool ACataclysmMinion::RowTrapCanBePlaced(const AActor* Player, ECataclysmAbilitySlot Slot)
{
	if (!IsValid(Player) || Slot == ECataclysmAbilitySlot::None)
	{
		return false;
	}
	// THE SAME QUESTION THE PLACING ASKS, and Calculated Chaos places one reserving nothing.
	return RoomForTraps(Player, SkillTrapReserveFor(Player, Slot)).bFits || UnreservedTrapDrainPerSecondFor(Player) > 0.0f;
}

ACataclysmMinion* ACataclysmMinion::PlaceRowTrap(AActor* Player, const FCataclysmWeaponSkill& Row,
												 const FVector& Location, bool bReservesFervour,
												 const ACataclysmMinion* Beside, const FVector* Facing)
{
	// THE SLOT IS THE KEY THE ROW SITS ON, or the one it was made for when it sits on none: `IsSkillTrap` asks for one,
	// and the skill levels read a trap's slot.
	const ECataclysmAbilitySlot Slot =
		Row.Slot != ECataclysmAbilitySlot::None ? Row.Slot : UCataclysmWeaponSkills::DesignedSlotOf(Row);
	if (!IsValid(Player) || Slot == ECataclysmAbilitySlot::None || !Row.Params.bPlacesTrap)
	{
		return nullptr;
	}

	// A TRAP SKILL'S TRAP RESERVES WHAT A SKILL TRAP OF ITS SLOT DOES, the Saboteur rework's slice (a) (approved
	// 2026-12-02), and is placed reserving nothing under Calculated Chaos when no old trap makes the room, as
	// `PlaceSkillTrap` places one. A LEFT TRAP RESERVES NOTHING, so it always fits, and only Precision Placement takes an
	// older one away for it.
	const float ReserveOfOne = SkillTrapReserveFor(Player, Slot);
	const float Reserve = bReservesFervour ? ReserveOfOne : 0.0f;
	const FTrapRoom Room = RoomForTraps(Player, Reserve, /*TrapsPlaced=*/1, Beside);
	const bool bNoRoom = !Room.bFits;
	if (bNoRoom && UnreservedTrapDrainPerSecondFor(Player) <= 0.0f)
	{
		UE_LOG(LogCataclysm, Log,
			TEXT("TRAP REFUSED: '%s' has no room in its pool for a trap reserving %.0f Fervour: %s. Nothing was placed."),
			*Row.Name, Reserve, *UCataclysmSkillTemplate::ReservedFervourByKindText(Player));
		return nullptr;
	}
	Room.ClearTheWay();

	// THE MACHINERY'S OWN TYPE ROW AND LIFE SPAN (T4), lengthened by the player's `minion_duration` rows naming its tags
	// as every skill trap's is, and none at all under "Traps do not expire" (M2 (a)).
	// OR THE ROW'S OWN LIFE, slice WS4c (issue #2972, P16): Vanishing Trap's "for 4 seconds", lengthened by the same rows,
	// and NOT made endless by "Traps do not expire", because the sentence states the window (a judgement).
	const bool bRowStatesItsLife = Row.Params.TrapLifeSeconds > 0.0f;
	ACataclysmMinion* Placed = Spawn(Player, Location, bRowStatesItsLife ? Row.Params.TrapLifeSeconds : SkillTrapSeconds,
									 /*bBurns=*/false, FString(SkillTrapTypeName));
	if (!Placed)
	{
		return nullptr;
	}
	if (Placed->TypeName != SkillTrapTypeName || !Placed->IsTrap())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("The minion type '%s' is missing or is not a trap, so '%s' placed no trap. Run "
				 "tools/generate_datatable_assets.py."), SkillTrapTypeName, *Row.Name);
		Placed->Destroy();
		return nullptr;
	}
	if (SkillTrapsDoNotExpireFor(Player) && !bRowStatesItsLife)
	{
		Placed->SetLifeSpan(0.0f);
	}

	// THE ROW, before the arming below reads its `ArmingSeconds`.
	FCataclysmPlacedTrap Trap;
	Trap.Slot = Slot;
	Trap.bCastsItsOwnRow = true;
	Trap.bOwnRowIsALeftTrap = !bReservesFervour;
	Trap.OwnRow = Row;
	Trap.Facing = FlatFacingOfATrap(*Player, Facing);
	Placed->CastAs(Trap);
	Placed->BeginSkillTrapArming(SkillTrapArmingSecondsFor(Player, Placed->TypeTags, Placed));

	// ITS RESERVE, and the spendable Fervour cut to what is left; NONE FOR ONE CALCULATED CHAOS PLACED, which is marked
	// so its drain finds it, AND NONE FOR A LEFT TRAP, which is not so marked and drains nothing.
	Placed->bSkillTrapUnreserved = bNoRoom;
	Placed->MadeRoomMorePercent = Room.MorePercent;
	if (bReservesFervour && !bNoRoom)
	{
		UCataclysmCommand::HoldReserve(Player, Placed, Reserve);
	}
	// PRECISION PLACEMENT'S READING IS OF WHAT A TRAP OF ITS SLOT RESERVES, a left trap's too: the bonus is for "every 4
	// traps your maximum Fervour could hold", and a trap that reserves nothing has no such number of its own (a judgement).
	TellOfATrapPlaced(Player, Placed, ReserveOfOne);

	// AND SCATTERSHOT'S SECOND, as `PlaceSkillTrap` places its own. ON THE GROUND WHERE THE FIRST IS WORN: the first is put
	// on its player after this returns.
	FVector Near = FVector::ZeroVector;
	if (!Beside && ScattershotBringsASecondTrap(Player, Placed, Near))
	{
		Placed->ScattershotsSecond = PlaceRowTrap(Player, Row, Near, bReservesFervour, /*Beside=*/Placed, Facing);
	}
	return Placed;
}

bool ACataclysmMinion::IsSkillTrap() const
{
	return SkillTrapSlot != ECataclysmAbilitySlot::None && IsTrap();
}

bool ACataclysmMinion::SkillTrapCastsAroundItsEnemy(ECataclysmAbilitySlot Slot)
{
	// "CENTERED ON THE TRIGGERING ENEMY", the words of the Special's, the Support's and the Ultimate's sentences.
	return Slot == ECataclysmAbilitySlot::Special || Slot == ECataclysmAbilitySlot::Support
		|| Slot == ECataclysmAbilitySlot::Ultimate;
}

bool ACataclysmMinion::SkillTrapsSkill(FCataclysmWeaponSkill& Out) const
{
	// A W8 TRAP'S IS THE ROW IT HOLDS, taken when it was placed, whatever its slot holds now (issue #2972, slice WS3).
	if (bSkillTrapCastsItsOwnRow)
	{
		Out = SkillTrapOwnRow;
		return true;
	}
	const FCataclysmWeaponSkill* Held = SkillHeldOn(Summoner, SkillTrapSlot);
	if (!Held)
	{
		return false;
	}
	Out = *Held;
	return true;
}

FName ACataclysmMinion::TypeItsTrapIsDrawnAs() const
{
	FCataclysmWeaponSkill Skill;
	return SkillTrapsSkill(Skill) ? UCataclysmDamageCalculation::DamageTypeFromTags(Skill.Tags) : NAME_None;
}

bool ACataclysmMinion::IsAWire() const
{
	return bSkillTrapCastsItsOwnRow && SkillTrapOwnRow.Params.bTrapIsAWire;
}

void ACataclysmMinion::WireEnds(float HalfCm, FVector& OutFrom, FVector& OutTo) const
{
	const FVector Ahead = SkillTrapFacing.IsNearlyZero() ? FVector::ForwardVector : SkillTrapFacing.GetSafeNormal2D();
	const FVector Across(-Ahead.Y, Ahead.X, 0.0f);
	OutFrom = GetActorLocation() - Across * HalfCm;
	OutTo = GetActorLocation() + Across * HalfCm;
}

TArray<AActor*> ACataclysmMinion::HostilesThatWouldSetItOff(float TriggerCm) const
{
	if (!IsAWire())
	{
		return HostilesWithin(TriggerCm);
	}
	FVector From;
	FVector To;
	WireEnds(TriggerCm, From, To);
	// ALONG THE GROUND, whatever the height an enemy's middle stands at.
	const auto OnTheGround = [](const FVector& At) { return FVector(At.X, At.Y, 0.0f); };
	const UWorld* World = GetWorld();
	// WHERE EACH STOOD AT THE LAST STEP, and only while that step was the last one due: a wire that waited after a trigger
	// is not set off by who walked over it meanwhile.
	const bool bLookedJustNow = World && WireLastLookedAtSeconds >= 0.0
		&& World->GetTimeSeconds() - WireLastLookedAtSeconds <= 2.0 * DeviceStepSeconds;
	TArray<AActor*> Near = HostilesWithin(TriggerCm + WireWatchesPastItCm);
	Near.RemoveAll([&](const AActor* Each)
	{
		const FVector Here = OnTheGround(Each->GetActorLocation());
		const float Touch = FMath::Max(WireTouchCm, UCataclysmTargeting::BodyRadiusOf(Each));
		if (FMath::PointDistToSegment(Here, OnTheGround(From), OnTheGround(To)) <= Touch)
		{
			return false;
		}
		const FVector* const Was = bLookedJustNow ? WireSawEachAt.Find(Each) : nullptr;
		FVector Where;
		return !Was || !FMath::SegmentIntersection2D(OnTheGround(*Was), Here, OnTheGround(From), OnTheGround(To), Where);
	});
	return Near;
}

void ACataclysmMinion::RememberWhoIsNearTheWire(float TriggerCm)
{
	const UWorld* World = GetWorld();
	if (!World || !IsAWire())
	{
		return;
	}
	WireSawEachAt.Reset();
	for (AActor* Each : HostilesWithin(TriggerCm + WireWatchesPastItCm))
	{
		WireSawEachAt.Add(Each, Each->GetActorLocation());
	}
	WireLastLookedAtSeconds = World->GetTimeSeconds();
}

bool ACataclysmMinion::StepSkillTrap()
{
	if (!IsSkillTrap() || IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(this))
	{
		return false;
	}

	// A WORN TRAP LOOKS FOR ITS ENEMY FROM WHERE ITS WEARER STANDS NOW (WAR-WHP-S-2), however long since the last tick.
	KeepOnItsWearer();

	// ARMED ONCE ITS AGE REACHES THE MARK (T1, M3), with the skill gadget's thousandth of a second for a world time
	// added up in floating point. The tint follows.
	if (!bSkillTrapArmed)
	{
		if (GetGameTimeSinceCreation() < SkillTrapArmsAtAgeSeconds - SkillGadgetClockAllowanceSeconds)
		{
			return false;
		}
		bSkillTrapArmed = true;
		ShowSkillTrapTint();
		AnnounceTrapArmed();
	}

	// A TRAP THAT CANNOT ACT, OF A PLAYER GONE OR DEAD, OR WHOSE SLOT IS NO LONGER CONVERTED, WAITS ARMED, as a skill
	// gadget casts nothing then (S11 and the gadget's judgement on a row taken off).
	AActor* const Player = Summoner.Get();
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (UCataclysmSkillEffects::CannotAct(this) || !IsValid(Player) || UCataclysmSkillEffects::IsDead(Player)
		|| !Theirs || !SkillTrapStillCasts(Theirs))
	{
		return false;
	}

	// THE FIRST ENEMY WITHIN ITS RADIUS, NEAREST FIRST (T2, M4), by the brain's measure along the floor.
	// OR, FOR A WIRE, THE FIRST ENEMY ON ITS LINE OR GONE OVER IT SINCE THE LAST STEP (Gut Wire, 2026-12-23).
	const float TriggerCm = SkillTrapTriggerRadiusCmFor(Player, TypeTags, SkillTrapBaseTriggerRadiusCm());
	TArray<AActor*> Near = HostilesThatWouldSetItOff(TriggerCm);
	RememberWhoIsNearTheWire(TriggerCm);

	// NOR ONE ANOTHER CAST OF ITS VOLLEY HAS STRUCK, when a cast of a gadget's volley placed it (`FCataclysmVolley`,
	// 2026-12-21): it could not strike that one, and would be used up on nobody. So an enemy that one wire of a volley cut
	// walks through the others and leaves them standing for the next enemy.
	if (PlacedByACastOfAVolley.Volley.IsValid())
	{
		Near.RemoveAll([this](const AActor* One)
		{
			return !PlacedByACastOfAVolley.Volley->MayStrike(One, PlacedByACastOfAVolley.CastNumber);
		});
	}

	// AND TOUCH OFF'S TRAP ONLY BY AN ENEMY THAT BURNS (2026-12-23): the others walk over it.
	FCataclysmWeaponSkill Holds;
	const bool bHoldsASkill = SkillTrapsSkill(Holds);
	UCataclysmMinionBodyComponent::Holds(*this, Holds);
	if (bHoldsASkill && NeedsABurningEnemy(Holds))
	{
		Near.RemoveAll([](const AActor* One) { return !Burns(One); });
	}

	// OR, FOR A TRAP THAT STRIKES EACH ENEMY ONCE, EVERY ENEMY WITHIN IT NOT YET STRUCK, each once, nearest first: the War
	// weapon skills' slice WS4c (issue #2972, P16), Vanishing Trap's "triggers on any enemy that walks over it". In one
	// step, so two enemies arriving together are both struck; the trap stays (`TriggerSkillTrap` does not use it up).
	if (SkillTrapStrikesEachEnemyOnce())
	{
		bool bStruckAny = false;
		for (AActor* One : Near)
		{
			if (IsActorBeingDestroyed())
			{
				break;
			}
			if (IsValid(One) && !SkillTrapHasStruck(One) && TriggerSkillTrap(One))
			{
				bStruckAny = true;
			}
		}
		return bStruckAny;
	}
	return !Near.IsEmpty() && TriggerSkillTrap(Near[0]);
}

bool ACataclysmMinion::SkillTrapStrikesEachEnemyOnce() const
{
	return bSkillTrapCastsItsOwnRow && SkillTrapOwnRow.Params.bTrapStrikesEach;
}

bool ACataclysmMinion::SkillTrapHasStruck(const AActor* Enemy) const
{
	return Enemy
		&& (SkillTrapEnemiesStruck.ContainsByPredicate(
				[Enemy](const TWeakObjectPtr<AActor>& Struck) { return Struck.Get() == Enemy; })
			|| !FCataclysmStruckOnce::MayStrike(WentOffTogetherWith.Get(), Enemy));
}

void ACataclysmMinion::StayForEachEnemyOnce()
{
	bSkillTrapStaysForEach = true;
	SkillTrapOwnRow.Params.bTrapStrikesEach = true;
	if (!WentOffTogetherWith.IsValid())
	{
		WentOffTogetherWith = MakeShared<FCataclysmStruckOnce>();
	}
}

bool ACataclysmMinion::GoOffWhereItStands()
{
	if (!IsSkillTrap() || IsActorBeingDestroyed())
	{
		return false;
	}
	// AT ITS OWN PLACE, WITH NO ENEMY (T11): `TriggerSkillTrap` casts from here when it is handed none, armed or not, and
	// EVEN WHILE IT WAITS AFTER A TRIGGER: "any remaining mines detonate", and this spends the mine below (2026-12-21).
	if (!TriggerSkillTrap(/*TriggeringEnemy=*/nullptr, /*bEvenForADeadPlayer=*/false, /*bEvenWhileItWaits=*/true))
	{
		return false;
	}
	// AND SPENT, whatever kept it: a rearm chance or Reinforced Housing leaves a triggered trap standing, and "any
	// remaining mines detonate" spends them (slice WS4c, P20; a judgement).
	if (!IsActorBeingDestroyed())
	{
		Destroy();
	}
	return true;
}

bool ACataclysmMinion::WaitsAfterATrigger() const
{
	// THE TIME ITS WAIT ENDS, less the thousandth of a second `StepSkillTrap` allows a world time added up in floating
	// point, so the step that arms it is never refused here.
	return IsSkillTrap() && SkillTrapTriggersMade > 0 && !bSkillTrapArmed && !SkillTrapStrikesEachEnemyOnce()
		&& GetGameTimeSinceCreation() < SkillTrapArmsAtAgeSeconds - SkillGadgetClockAllowanceSeconds;
}

bool ACataclysmMinion::TriggerSkillTrap(AActor* TriggeringEnemy, bool bEvenForADeadPlayer, bool bEvenWhileItWaits)
{
	AActor* const Player = Summoner.Get();
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (!IsSkillTrap() || IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(this) || !Theirs
		|| (!bEvenForADeadPlayer && UCataclysmSkillEffects::IsDead(Player)))
	{
		return false;
	}

	// "IT CAN TRIGGER AGAIN ONLY AFTER 3 SECONDS" (line 13 of the Saboteur's changes, approved 2026-12-21), whatever sets
	// it off: an enemy's step never reaches here before then, and every row, wire and skill does.
	if (!bEvenWhileItWaits && WaitsAfterATrigger())
	{
		return false;
	}

	// A SKILL THAT CANNOT BE CAST NEVER TRIGGERS (T8, the gadget's S10): the trap stays as it is and is not used up.
	FCataclysmWeaponSkill Skill;
	if (!SkillTrapsSkill(Skill) || !SkillGadgetMayCast(Skill))
	{
		return false;
	}

	// NOR ONE THAT WOULD REFUSE ITSELF NOW, ASKED BEFORE THE PULL AND THE STUN BELOW, which an enemy standing on the trap would
	// else take on every step (2026-12-23): a self buff that may not be granted, or Touch Off with nobody burning, the enemy
	// that sets it off or, with none, anybody in its reach.
	if (Skill.Shape == ECataclysmSkillShape::SelfBuff && !MayGiveTheBuff(Player, *Theirs, Skill))
	{
		return false;
	}
	if (NeedsABurningEnemy(Skill)
		&& !(IsValid(TriggeringEnemy) ? Burns(TriggeringEnemy)
									  : AnEnemyBurnsWithin(UCataclysmSkillTemplate::SurelyReachesCm(Player, Skill))))
	{
		return false;
	}

	// "WHEN A TRAP TRIGGERS, ALL ENEMIES WITHIN 4-6 METERS ARE PULLED TOWARD THE BLAST CENTER" (traps layer 6, J7, J8):
	// BEFORE THE CAST, so the pulled are in the blast, and before the place and the aim below are read, so a cast centred
	// on the triggering enemy is centred where the pull has left it. Nothing without the row; a forced trap pulls too.
	PullEnemiesToThisSkillTrap(Player);

	// THE PLAYER'S OWN ROW, WITH `Type.Trap` ADDED AND NOT `Type.Deployable` (M5), so the trap rows reach it and the
	// gadget rows do not (a trap is not a gadget, 2026-10-07). AT THE ENEMY FROM HERE, OR FROM THE ENEMY'S PLACE; with
	// no enemy, at this trap's own place (T11).
	FCataclysmWeaponSkill AsTheTraps = AsADeviceCasts(Skill);
	AsTheTraps.Tags.AddTag(TagOfATrap());
	// AND NEVER A TRAP AGAIN: a row stating `PlacesTrap=1` (W8, issue #2972) is cast for what it does, its strike or its
	// shot, and does not place another trap. A W8 trap holds its row with the flag already off; a converted slot that
	// holds a W8 row casts that row's effect the same way.
	AsTheTraps.Params.bPlacesTrap = false;
	// AND ITS CIRCLE AS WIDE AS THE WAIT HAS MADE IT, WHEN A ROW SAYS SO (Impaler's skill enchantment, WAR-SPR-H-2,
	// 2026-12-21): see `TrapBlastGrowsMetresPerSecondStat`. Before the cast, which widens it by area of effect.
	AsTheTraps.Params.RadiusCm = GrownBlastRadiusCm(AsTheTraps.Params.RadiusCm, Skill.Tags);
	AActor* const Enemy = IsValid(TriggeringEnemy) ? TriggeringEnemy : nullptr;
	const FVector Place = Enemy ? Enemy->GetActorLocation() : GetActorLocation();
	// BY THE SENTENCE OF THE SLOT THE SKILL WAS MADE FOR, NOT THE KEY THE TRAP WAS PLACED FROM: ruled 2026-10-25 (Q-L3b,
	// under O1), so an Ultimate on the Heavy key casts as the Ultimate's sentence says. Issue #837 layer 3.
	const ECataclysmAbilitySlot SentenceSlot = UCataclysmWeaponSkills::DesignedSlotOf(Skill);
	// A W8 TRAP BY ITS ROW'S SHAPE INSTEAD, whatever its slot (issue #2972): a strike from the triggering enemy's place, a
	// shot from the trap at that enemy, and a strike that pulls or drags from the trap, so it hauls to the trap
	// (`RowTrapCastsFromItsEnemy`, ruled 2026-11-28). The slot sentences below are the converted slots'.
	// A LINE GOES FROM THE TRAP TOWARD ITS ENEMY, whatever the slot: from the enemy's place it would begin where it leads.
	const bool bFromThePlace = !Enemy
		|| (AsTheTraps.Params.StrikeLineCm <= 0.0f
			&& (bSkillTrapCastsItsOwnRow ? RowTrapCastsFromItsEnemy(Skill, Theirs)
										 : SkillTrapCastsAroundItsEnemy(SentenceSlot)));
	// THE BASIC ATTACK AND THE HEAVY "FIRE ... AT THE NEAREST ENEMY" (ruled 2026-10-21): at the nearest living enemy now,
	// which the triggering enemy usually is; the slots cast around it keep the triggering enemy. A W8 TRAP KEEPS THE
	// TRIGGERING ENEMY: its rows name "the first enemy" to come near, never the nearest.
	AActor* const AimedAtEnemy = !bSkillTrapCastsItsOwnRow && SkillTrapFiresAtTheNearestEnemy(SentenceSlot)
		? SkillTrapNearestEnemyTo(Enemy)
		: Enemy;
	// A STRIKE CAST FROM THE TRAP REACHES AT LEAST AS FAR AS THE TRAP'S TRIGGER RADIUS (ruled 2026-12-23), so the enemy that
	// set it off is struck: a dagger's swing reaches 1.5 m and a trap goes off at 3.
	if (!bFromThePlace)
	{
		ReachAtLeast(AsTheTraps, SkillTrapTriggerRadiusCmFor(Player, TypeTags, SkillTrapBaseTriggerRadiusCm()));
	}
	// AND IT POINTS FROM THE TRAP THROUGH THAT ENEMY where it is cast round it, or, with no enemy or one standing on the
	// trap, the way the player was aiming when the trap was placed (ruled 2026-12-23).
	FVector Points = Enemy ? Enemy->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
	Points.Z = 0.0f;
	Points = Points.IsNearlyZero(1.0f) ? SkillTrapFacing : Points.GetSafeNormal();

	// THE ENEMY THAT SET IT OFF, AND NOTHING TAKEN FROM IT YET: `ApplyHit` keeps what the cast's blows take from it, for
	// the slow's ailment rule (the owner, 2026-10-21; a tenth of maximum health until the ruling of 2026-11-26, more than
	// nought dealt since).
	SkillTrapTriggeringEnemy = Enemy;
	SkillTrapTookFromItsEnemy = 0.0f;

	// CONCEALED (R20, ruled 2026-11-27): "The first enemy to trigger each of your traps is stunned for 1 second", before
	// the cast, on this trap's first triggering only.
	const float StunSeconds = ConcealedStunSecondsFor(Player);
	if (Enemy && StunSeconds > 0.0f && SkillTrapTriggersMade == 0)
	{
		UCataclysmSkillEffects::ApplyStun(Player, Enemy, StunSeconds, /*DamageDealt=*/0.0f, /*bStunIsDesigned=*/true);
	}

	// THE LAST SURPRISE: the only trap standing arms it with what every trap dealt in the last 10 s, before its cast
	// starts, so its own blows are not counted (ruled 2026-11-28). Put back if the cast does not start.
	const bool bLastSurprise = SkillTrapsOf(Player).Num() == 1 && Theirs->ArmLastSurprise(this);
	// AND THIS TRIGGER'S SHARE OF THAT ENEMY'S MAXIMUM HEALTH NOT YET ADDED: once per trigger (traps layer 4, F6).
	bSkillTrapGaveItsEnemysHealthShare = false;
	// COUNTED BEFORE THE CAST, WHICH STRIKES AS IT STARTS, so a Strike's blow is priced as this triggering's, as a late
	// shot's is: Reinforced Housing's "each earlier trigger" and Ambush's "not yet triggered" both read this count. Until
	// 2026-12-21 it was counted after the start, so a Strike's blow was read as the triggering before it. Taken back if
	// nothing starts.
	++SkillTrapTriggersMade;
	// NO REACH IS ASKED: a target or a place is always given, so the search by reach is never made.
	if (!StartPlayersSkillFromHere(Player, AsTheTraps, /*SkillReachCm=*/0.0f, AimedAtEnemy,
								   bFromThePlace ? &Place : nullptr, /*ShotDamageMultiplier=*/1.0f, &Points))
	{
		--SkillTrapTriggersMade;
		if (bLastSurprise)
		{
			Theirs->DisarmLastSurprise();
		}
		return false;
	}

	UCataclysmMinionBodyComponent::GoesOff(*this, Enemy);
	NextSetOffIsSeenLaterSeconds = 0.0f;

	// AND THE ENEMY THAT SET IT OFF REMEMBERS IT, the first triggering of this player's traps it set off and no later
	// one: this trap and this triggering's count. The Saboteur's device conditions, 2026-11-25, for Ambush's
	// `target_not_yet_triggered_your_trap`. Written once the cast has started; this triggering's blows on that enemy, a
	// late one included, are still judged "not yet triggered", because the condition sets this triggering aside
	// (`TriggeredATrapOfOtherThan`). A LATER TRIGGERING OF THIS SAME TRAP, rearmed, is not set aside: the coordinating
	// session's ruling of that day.
	if (Enemy)
	{
		if (UCataclysmAbilitySystemComponent* EnemysOwn =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy)))
		{
			EnemysOwn->NoteTriggeredATrapOf(Theirs, this, SkillTrapTriggersMade);
		}
	}

	// TOLD BEFORE IT IS USED UP (M5), with the trap's tags and the enemy that set it off (T13), so a row can find it, AND
	// WHAT THE CAST HAS TAKEN FROM THAT ENEMY SO FAR as the amount, which the slow's ailment rule reads (more than nought
	// since the owner's ruling of 2026-11-26; a tenth of maximum health until then).
	const FGameplayTagContainer TrapTags = TypeTags;
	// AND WHICH TRAP IT IS, while the event is raised, so a slow no blow has yet earned can wait for a later blow of this
	// cast (ruled 2026-10-21, brief 60c).
	Theirs->SkillTrapRaisingItsTrigger = this;
	Theirs->ActOnEvent(FName(TEXT("trap_triggered")), &TrapTags, /*EventAmount=*/SkillTrapTookFromItsEnemy,
					   /*bLanded=*/true, Enemy);
	Theirs->SkillTrapRaisingItsTrigger.Reset();

	// AND THE SABOTEUR'S FERVOUR FOR THE TRIGGER, once per trigger as the event is. Nought for every character without
	// `fervour_per_trap_triggered`. Slice C, 2026-11-24.
	FCataclysmWarFervour::GainOnTrapTriggered(Theirs, TrapTags);

	// AND THE TAUNTS IT HOLDS END, "until the trap goes off" (Baited, V4a, ruled 2026-11-25): a trap that rearms below is
	// not destroyed, so its taunts would otherwise run on. A used-up trap's would end by themselves.
	UCataclysmTaunt::EndTauntsBy(this);

	// OR IT IS WORN, and is armed again after the worn trap's seconds and never used up: Snare Line's "lashes out at the
	// first enemy to come within 4 meters of you, once every 3 seconds" (WAR-WHP-S-2, accepted 2026-12-13). BEFORE THE
	// RULES BELOW, which would use it up, keep it for each enemy once, or roll to rearm it at the ordinary arming time.
	if (IsWorn() && !IsActorBeingDestroyed())
	{
		BeginSkillTrapArming(WornRearmSeconds);
		return true;
	}

	// OR IT IS NOT USED UP AT ALL: a trap that strikes each enemy once keeps the enemy it struck and stands, armed, until
	// its life ends. The War weapon skills' slice WS4c (issue #2972, P16), Vanishing Trap's blade trap, "triggers on any
	// enemy that walks over it for 4 seconds". ONLY FOR A TRIGGERING BY AN ENEMY: one set off with none (a set-off at its
	// own place) has struck nobody in particular and is used up below as any trap is.
	if (Enemy && SkillTrapStrikesEachEnemyOnce() && !IsActorBeingDestroyed())
	{
		SkillTrapEnemiesStruck.AddUnique(TWeakObjectPtr<AActor>(Enemy));
		return true;
	}

	// OR REINFORCED HOUSING KEEPS IT: "A triggered trap stays and reserves 15 more Fervour once, reduced by 1 per point;
	// with no room, it is used up. It can trigger again only after 3 seconds" (the reserve since the Saboteur rework's slice
	// (b), 2026-12-03; the 3 seconds since the owner's approval of 2026-12-21). HELD ONCE, on this trap, and released with
	// it; every trigger after it keeps the trap and takes nothing. ASKED AGAIN AT A LATER TRIGGER ONLY WHEN IT WAS NEVER
	// HELD, for a trap the rearm roll below kept after the reserve had no room.
	// OR IT REARMS, "Triggered traps have a 25%-50% chance to reset and rearm after 3 seconds instead of being consumed"
	// (traps layer 4, F1 to F3): ROLLED AT EVERY TRIGGER, after the event above, which is raised at every trigger.
	// EITHER WAY IT STAYS where it is and is ARMED AGAIN AFTER `SkillTrapKeptSeconds`, which nothing shortens
	// (`WaitsAfterATrigger`): until 2026-12-21 the ordinary arming time, nought under Hair Trigger. It keeps the life span it
	// was placed with and still counts among its player's traps; and, not used up, it is not kept among the used-up traps, so
	// a later blow of its cast finds it standing.
	const float ReuseReserve = ReinforcedHousingCostFor(Player);
	if (!IsActorBeingDestroyed() && ReuseReserve >= 0.0f
		&& (bReinforcedHousingHeld
			|| UCataclysmCommand::HoldExtraReserve(Player, this, ReuseReserve, TEXT("Reinforced Housing"))))
	{
		bReinforcedHousingHeld = true;
		BeginSkillTrapArming(SkillTrapKeptSeconds);
		return true;
	}

	if (!IsActorBeingDestroyed() && SkillTrapRollsToRearm(Player))
	{
		BeginSkillTrapArming(SkillTrapKeptSeconds);
		return true;
	}

	// AND KEPT ON THE PLAYER AS USED UP, with its type tags, so a blow of its cast landing after it is gone (a shot, a
	// rack's throw, a buried weapon's leap, a zone laid where a shot ends) is still priced and announced as the trap's
	// (ruled 2026-10-21, #2462).
	Theirs->NoteSkillTrapSpent(this, TypeTags);

	// USED UP: destroyed, with no explosion and no `gadget_destroyed`, because `HandleDeath` is not run.
	Destroy();
	return true;
}

const ACataclysmMinion* ACataclysmMinion::SkillTrapCasting(const UGameplayAbility* Skill)
{
	const UCataclysmSkillTemplate* Template = Cast<const UCataclysmSkillTemplate>(Skill);
	const ACataclysmMinion* Trap = Template ? Cast<const ACataclysmMinion>(Template->FreeRepeatCastBy.Get()) : nullptr;
	return Trap && Trap->IsSkillTrap() ? Trap : nullptr;
}

const ACataclysmMinion* ACataclysmMinion::SkillTrapCasting(const FCataclysmHitDelivery& Delivery)
{
	const ACataclysmMinion* Carried = Cast<const ACataclysmMinion>(Delivery.CastBy.Get());
	return Carried && Carried->IsSkillTrap() ? Carried : SkillTrapCasting(Delivery.Skill.Get());
}

FLinearColor ACataclysmMinion::SkillTrapTintFor(bool bArmed)
{
	// A JUDGEMENT OF THE WRITING SESSION: a dark grey that reads as "not yet" and an ember orange that reads as live.
	return bArmed ? FLinearColor(1.0f, 0.35f, 0.05f) : FLinearColor(0.12f, 0.12f, 0.12f);
}

void ACataclysmMinion::ShowSkillTrapTint()
{
	SkillTrapTintShown = SkillTrapTintFor(bSkillTrapArmed);
	UCataclysmMinionBodyComponent::Armed(*this, bSkillTrapArmed);
	if (PlaceholderBody)
	{
		if (UMaterialInstanceDynamic* Paint = PlaceholderBody->CreateDynamicMaterialInstance(0))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), SkillTrapTintShown);
		}
	}
}

// ==========================================================================
// Traps, layer 2: the basic attack's and the Heavy's aim. Ruled 2026-10-21 (L3, and the heavy trap's aim).
// ==========================================================================

bool ACataclysmMinion::SkillTrapFiresAtTheNearestEnemy(ECataclysmAbilitySlot Slot)
{
	// "FIRES YOUR BASIC ATTACK AT THE NEAREST ENEMY" AND "FIRES YOUR HEAVY ATTACK AT THE NEAREST ENEMY": the same words
	// get the same reading (ruled 2026-10-21).
	return Slot == ECataclysmAbilitySlot::BasicAttack || Slot == ECataclysmAbilitySlot::Heavy;
}

AActor* ACataclysmMinion::SkillTrapNearestEnemyTo(AActor* TriggeringEnemy) const
{
	if (!IsValid(TriggeringEnemy))
	{
		return nullptr;
	}

	// NO FARTHER THAN THE ENEMY THAT SET IT OFF STANDS, so anything nearer is inside the search; the sphere finds that
	// enemy itself, and the brain's measure along the floor keeps it, since a distance along the floor is never longer.
	// The search leaves the dead out, so a triggering enemy already dead gives way to the nearest living one, and with
	// none living the cast goes at the triggering enemy as layer 1's did.
	const float NoFartherCm = FVector::Dist(GetActorLocation(), TriggeringEnemy->GetActorLocation());
	const TArray<AActor*> Living = HostilesWithin(NoFartherCm);
	return Living.IsEmpty() ? TriggeringEnemy : Living[0];
}

// ==========================================================================
// Traps, layer 3: the no-expire flag. Ruled 2026-10-21 (M2). The cap bonus (M1) went with the cap, issue #2787.
// ==========================================================================

const TCHAR* ACataclysmMinion::TrapsDoNotExpireStat = TEXT("traps_do_not_expire");
const TCHAR* ACataclysmMinion::TrapsNotSetOffWhileArmingStat = TEXT("traps_not_set_off_while_arming");

namespace
{
	/** The player's own figure of `Stat` for its traps, asked with `Type.Trap` alone, or nought with no stat line. */
	float SkillTrapFigureOf(const AActor* Player, const TCHAR* Stat)
	{
		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
		return Theirs ? Theirs->StatForSkill(FName(Stat), FGameplayTagContainer(TagOfATrap()), /*Fallback=*/0.0f) : 0.0f;
	}
}

bool ACataclysmMinion::SkillTrapsDoNotExpireFor(const AActor* Player)
{
	return SkillTrapFigureOf(Player, TrapsDoNotExpireStat) > 0.0f;
}

void ACataclysmMinion::NoteSkillTrapBlowOn(const AActor* Struck, float DealtToHealth) const
{
	// THE LARGEST SINGLE BLOW, since the ailment rule is asked of one blow and not of a sum (it was a tenth of maximum
	// health until the owner's ruling of 2026-11-26, when the largest blow decided it; more than nought since).
	if (Struck && Struck == SkillTrapTriggeringEnemy.Get())
	{
		SkillTrapTookFromItsEnemy = FMath::Max(SkillTrapTookFromItsEnemy, DealtToHealth);
	}
}

// ==========================================================================
// Traps, layer 4: the rearm chance, and the three hooks on a trap's blow on its triggering enemy. Ruled 2026-10-21
// (F1 to F9); the header carries the rulings.
// ==========================================================================

const TCHAR* ACataclysmMinion::TrapRearmChanceStat = TEXT("trap_rearm_chance");
const TCHAR* ACataclysmMinion::TrapDamageToTriggeringEnemyStat = TEXT("trap_damage_to_triggering_enemy");
const TCHAR* ACataclysmMinion::TrapTriggeringEnemyMaxHealthDamageStat = TEXT("trap_triggering_enemy_max_health_damage");
const TCHAR* ACataclysmMinion::TrapDamageOverTimeShareStat = TEXT("trap_damage_over_time_share");

float ACataclysmMinion::SkillTrapRearmChanceFor(const AActor* Player)
{
	return FMath::Max(0.0f, SkillTrapFigureOf(Player, TrapRearmChanceStat));
}

bool ACataclysmMinion::SkillTrapRollsToRearm(const AActor* Player)
{
	// A CHANCE OF 100 IS ALWAYS AND ONE OF NOUGHT NEVER, compared rather than rolled, as a held skill's trigger compares
	// its chance; between them a roll below the chance passes.
	const float Chance = SkillTrapRearmChanceFor(Player);
	return Chance >= 100.0f || (Chance > 0.0f && FMath::FRandRange(0.0f, 100.0f) < Chance);
}

float ACataclysmMinion::SkillTrapIncreaseOnItsEnemyFor(const AActor* Player)
{
	return SkillTrapIncreasesOf(Player, TrapDamageToTriggeringEnemyStat, FGameplayTagContainer(TagOfATrap()));
}

float ACataclysmMinion::SkillTrapShareOfItsEnemysHealthFor(const AActor* Player)
{
	return FMath::Max(0.0f, SkillTrapFigureOf(Player, TrapTriggeringEnemyMaxHealthDamageStat));
}

float ACataclysmMinion::SkillTrapShareAsDamageOverTimeFor(const AActor* Player)
{
	return FMath::Max(0.0f, SkillTrapFigureOf(Player, TrapDamageOverTimeShareStat));
}

bool ACataclysmMinion::LaySkillTrapsDamageOverTime(AActor* Player, AActor* Struck, float DealtToHealth, FName SkillRow,
												   float Landed)
{
	// A GENERIC DAMAGE OVER TIME AND NOT AN AILMENT (F9): its own tag, so a second blow lays over it as every damage over
	// time does, the stronger a second replacing it and a weaker refreshing its time, and it never stacks.
	const FGameplayTag Generic =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Generic")), /*ErrorIfNotFound=*/false);
	const float SharePercent = SkillTrapShareAsDamageOverTimeFor(Player);
	if (SharePercent <= 0.0f || !Generic.IsValid() || !IsValid(Struck) || UCataclysmSkillEffects::IsDead(Struck))
	{
		return false;
	}

	// THE OWNER'S RULE FOR EVERY LASTING EFFECT A TRAP LAYS ON AN ENEMY (F9, "Follow the tenth rule"), which is the rule
	// for every ailment that is not the skill's own. Since the owner's ruling of 2026-11-26 that rule asks a blow that
	// dealt more than nought, its shield's part counted, and no longer a tenth of maximum health. The share below is
	// still a share of what reached health.
	if (!UCataclysmAilments::BlowCanCarryAnAilment(Struck, Landed >= 0.0f ? Landed : DealtToHealth))
	{
		return false;
	}

	// THE SHARE OF WHAT THE BLOW TOOK, OVER THE SENTENCE'S 3 SECONDS AT ONE TICK A SECOND, and NOT RAISED BY THE PLAYER'S
	// OWN DAMAGE OVER TIME STATS: the blow it is a share of was priced with the player's numbers already, and the
	// sentence states its time. The target's own resistances and duration rows still meet it, as every tick.
	const float Whole = DealtToHealth * SharePercent / 100.0f;
	const float Ticks = SkillTrapDamageOverTimeSeconds / UCataclysmSkillEffects::BaseSecondsPerTick;
	// AND THE TRAP'S SKILL'S ROW, so each tick credits that skill (issue #2764, slice 2a). NO LEVEL FACTOR: unscaled by
	// its instigator, and its figure is a share of the trap's blow, which was already priced at the skill's level.
	return UCataclysmSkillEffects::ApplyDamageOverTime(Player, Struck, Whole / Ticks, SkillTrapDamageOverTimeSeconds,
													   Generic, /*bScalesWithInstigator=*/false,
													   /*DealtBy=*/nullptr, /*Skill=*/nullptr,
													   /*DamageType=*/NAME_None, /*bIsConvertedDamage=*/false,
													   /*SkillTagsWithNoSkill=*/nullptr, /*SkillRowWithNoSkill=*/SkillRow);
}

// ==========================================================================
// Traps, layer 5: arming and setting off the player's other traps. Ruled 2026-10-22 (H1 to H11; H5 (b) by the owner);
// the header carries the rulings.
// ==========================================================================

namespace
{
	/**
	 * `Player`'s standing skill traps other than `Except`, within `RadiusCm` of `Place` along the floor, or every one for
	 * a null `Place`, the oldest first. A dead trap is not standing.
	 */
	TArray<ACataclysmMinion*> SkillTrapsStandingNear(const AActor* Player, const FVector* Place, float RadiusCm,
													 const AActor* Except)
	{
		TArray<ACataclysmMinion*> Near = ACataclysmMinion::SkillTrapsOf(Player);
		Near.RemoveAll([Place, RadiusCm, Except](const ACataclysmMinion* Each)
		{
			return Each == Except || UCataclysmSkillEffects::IsDead(Each)
				|| (Place && FVector::Dist2D(*Place, Each->GetActorLocation()) > RadiusCm);
		});
		return Near;
	}

	/** Of `Traps`, only the one nearest `Place` along the floor, the older of two at one distance; none stays none. */
	void KeepTheSkillTrapNearest(TArray<ACataclysmMinion*>& Traps, const FVector& Place)
	{
		ACataclysmMinion* Nearest = nullptr;
		double NearestSquared = 0.0;
		// OLDEST FIRST, so a later trap at the same distance does not displace an earlier one.
		for (ACataclysmMinion* Each : Traps)
		{
			const double Squared = FVector::DistSquared2D(Place, Each->GetActorLocation());
			if (!Nearest || Squared < NearestSquared)
			{
				Nearest = Each;
				NearestSquared = Squared;
			}
		}
		Traps.Reset();
		if (Nearest)
		{
			Traps.Add(Nearest);
		}
	}
}

int32 ACataclysmMinion::ArmSkillTrapsNear(const AActor* Player, const FVector& Place, float RadiusCm, bool bNearestOnly,
										  const AActor* Except)
{
	// ONLY THE UNARMED ARE COUNTED, so "the nearest unarmed trap" passes over an armed one nearer (H2), AND NONE WAITING
	// AFTER A TRIGGER, whose 3 seconds nothing shortens (line 13 of the Saboteur's changes, approved 2026-12-21).
	TArray<ACataclysmMinion*> Unarmed = SkillTrapsStandingNear(Player, &Place, RadiusCm, Except);
	Unarmed.RemoveAll([](const ACataclysmMinion* Each) { return Each->bSkillTrapArmed || Each->WaitsAfterATrigger(); });
	if (bNearestOnly)
	{
		KeepTheSkillTrapNearest(Unarmed, Place);
	}
	// THE SHOCKWAVE ITSELF, as far as it arms (2026-12-23). Not for the row that arms the nearest one only, which names none.
	if (!bNearestOnly)
	{
		// IN THE COLOURS OF THE TRAP THAT SENDS IT, or of the player's weapon when a gadget's end does.
		const ACataclysmMinion* const Sender = Cast<const ACataclysmMinion>(Except);
		FCataclysmSkillVisuals::PlayForADevice(Player, ECataclysmVisualMoment::DeviceWave, Place, Place, RadiusCm, 1.0f, nullptr,
											   Sender ? Sender->TypeItsTrapIsDrawnAs() : NAME_None);
	}
	for (ACataclysmMinion* Each : Unarmed)
	{
		// AS IF ITS ARMING TIME HAD PASSED, AND DRAWN ARMED (H2). Its life span and the cap as they were. AND `trap_armed`
		// SINCE V4a (2026-11-25), ruled "at every arming path": raised on the next tick, since this runs inside a row's
		// action.
		Each->bSkillTrapArmed = true;
		Each->SkillTrapArmsAtAgeSeconds = FMath::Min(Each->SkillTrapArmsAtAgeSeconds, Each->GetGameTimeSinceCreation());
		Each->ShowSkillTrapTint();
		if (!bNearestOnly)
		{
			FCataclysmSkillVisuals::PlayForADevice(Player, ECataclysmVisualMoment::DeviceFlares, Each->GetActorLocation(), Each->GetActorLocation(), 0.0f, 0.6f,
												   nullptr, Each->TypeItsTrapIsDrawnAs());
		}
		Each->AnnounceTrapArmed();
	}
	return Unarmed.Num();
}

int32 ACataclysmMinion::SetOffSkillTrapsNear(AActor* Player, const FVector* Place, float RadiusCm, bool bNearestOnly,
											 const AActor* Except, bool bEvenForADeadPlayer, float SeenLaterSeconds)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (!Theirs)
	{
		return 0;
	}

	// THE LIST TAKEN ONCE, BEFORE THE FIRST IS SET OFF, as `FireEveryGadgetAtTheDeathOf` takes its own: armed and unarmed
	// alike (H4), none already set off in this chain (H5 (b)), none that cannot act or whose slot is no longer converted,
	// as its own step casts nothing then.
	TArray<ACataclysmMinion*> Standing = SkillTrapsStandingNear(Player, Place, RadiusCm, Except);
	const TArray<TWeakObjectPtr<AActor>>& SetOffThisChain = Theirs->SkillTrapsSetOffThisChain;
	// AND NONE STILL ARMING, FOR A PLAYER HOLDING DELAYED FUSE'S FLAG (the C1 plan, ruled 2026-11-25): "cannot be
	// accidentally triggered by you or your gadgets during the arming period". Without it, armed and unarmed alike (H4).
	const bool bSparesTheArming = SkillTrapFigureOf(Player, TrapsNotSetOffWhileArmingStat) > 0.0f;
	Standing.RemoveAll([&SetOffThisChain, Theirs, bSparesTheArming](const ACataclysmMinion* Each)
	{
		// A STANDING TRAP IS ITSELF IN THE LIST WHILE IT STANDS, so comparing what the list names now is enough here.
		const bool bSetOffAlready = SetOffThisChain.ContainsByPredicate([Each](const TWeakObjectPtr<AActor>& Fired)
		{
			return Fired.Get() == Each;
		});
		// AND NONE WAITING AFTER A TRIGGER, so "the nearest trap" is the nearest that can go off (2026-12-21).
		return bSetOffAlready || UCataclysmSkillEffects::CannotAct(Each) || !Each->SkillTrapStillCasts(Theirs)
			|| Each->WaitsAfterATrigger() || (bSparesTheArming && !Each->bSkillTrapArmed);
	});
	if (bNearestOnly && Place)
	{
		KeepTheSkillTrapNearest(Standing, *Place);
	}

	// RECORDED, NOT SET OFF HERE (G-1 (a)): the outermost drain sets each off at depth nought, as a whole trigger. INTO THE
	// CHAIN WHEN RECORDED, before it goes off, so it is never recorded twice and nothing its own `trap_triggered` sets in
	// motion can choose it again.
	for (ACataclysmMinion* Each : Standing)
	{
		Each->NextSetOffIsSeenLaterSeconds = SeenLaterSeconds;
		Theirs->SkillTrapsSetOffThisChain.Add(TWeakObjectPtr<AActor>(Each));
		Theirs->QueueSkillTrapSetOff(Each, bEvenForADeadPlayer);
	}
	return Standing.Num();
}

AActor* ACataclysmMinion::SkillTrapEnemyForAForcedTrigger() const
{
	// ITS OWN TRIGGER RADIUS, as its step measures it, nearest first and leaving out the dead.
	const TArray<AActor*> Near =
		HostilesThatWouldSetItOff(SkillTrapTriggerRadiusCmFor(Summoner.Get(), TypeTags, SkillTrapBaseTriggerRadiusCm()));
	return Near.IsEmpty() ? nullptr : Near[0];
}

// ==========================================================================
// Traps, layer 6: a nearby gadget fires at a trap's enemy, and a trap pulls enemies into its blast. Ruled 2026-10-22 (J1
// to J10), every gadget since 2026-12-21; the header carries the rulings.
// ==========================================================================

const TCHAR* ACataclysmMinion::TrapPullRadiusStat = TEXT("trap_pull_radius");

bool ACataclysmMinion::CanFireAShot() const
{
	// A TRAP, AN IMP AND A MOTE ARE NO GADGET. STANDING AND ABLE TO ACT, for either kind.
	if (!IsGadget() || IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(this)
		|| UCataclysmSkillEffects::CannotAct(this) || IsStillRising())
	{
		return false;
	}
	if (!IsSkillGadget())
	{
		return OwnDamagePerHit > 0.0f || !BoltedAttacks.IsEmpty();
	}
	// OF A SLOT STILL CONVERTED, as a gadget that could cast nothing is no active gadget.
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Summoner));
	return Theirs && Theirs->SlotIsASkillGadget(SkillGadgetSlot);
}

bool ACataclysmMinion::CanFireAShotAt(const AActor* Enemy) const
{
	if (!CanFireAShot() || !IsValid(Enemy))
	{
		return false;
	}
	if (IsSkillGadget())
	{
		FCataclysmWeaponSkill Skill;
		return SkillGadgetsSkill(Skill) && SkillGadgetMayCast(Skill) && SkillGadgetReaches(Skill, Enemy)
			&& !WaitsForAFire(Skill);
	}
	if (FVector::Dist2D(GetActorLocation(), Enemy->GetActorLocation())
		<= ReachCm + ReachAllowanceCm + FCataclysmPlacedThingRoom::SolidRadiusToward(Enemy, GetActorLocation()))
	{
		return true;
	}
	// OR A SKILL BOLTED ONTO A MACHINE, by that skill's own reach.
	return BoltedAttacks.ContainsByPredicate([this, Enemy](const FBoltedAttack& Each)
	{
		const FCataclysmWeaponSkill* Held = SkillHeldOn(Summoner, Each.Slot);
		return Held && SkillGadgetMayCast(*Held) && SkillGadgetReaches(*Held, Enemy) && !WaitsForAFire(*Held);
	});
}

ACataclysmMinion* ACataclysmMinion::GadgetThatCanFireNearestTo(const AActor* Player, const FVector& Place, float RadiusCm,
															   const AActor* Enemy)
{
	// ALONG THE FLOOR, the oldest first, so a later gadget at the same distance does not displace an earlier one.
	ACataclysmMinion* Nearest = nullptr;
	double NearestSquared = 0.0;
	TArray<ACataclysmMinion*> Standing;
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Player))
	{
		ACataclysmMinion* AsGadget = Cast<ACataclysmMinion>(Follower);
		if (IsValid(AsGadget) && (Enemy ? AsGadget->CanFireAShotAt(Enemy) : AsGadget->CanFireAShot()))
		{
			Standing.Add(AsGadget);
		}
	}
	Standing.Sort([](const ACataclysmMinion& Left, const ACataclysmMinion& Right)
	{
		return Left.SpawnOrder < Right.SpawnOrder;
	});
	for (ACataclysmMinion* Each : Standing)
	{
		const double Squared = FVector::DistSquared2D(Place, Each->GetActorLocation());
		// A RADIUS OF NOUGHT IS ANY DISTANCE (J5).
		if (RadiusCm > 0.0f && Squared > FMath::Square(static_cast<double>(RadiusCm + ReachAllowanceCm)))
		{
			continue;
		}
		if (!Nearest || Squared < NearestSquared)
		{
			Nearest = Each;
			NearestSquared = Squared;
		}
	}
	return Nearest;
}

bool ACataclysmMinion::AnswerWithItsOwnBlow(AActor* Enemy, float DamageMultiplier)
{
	if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || UCataclysmSkillEffects::IsDead(this)
		|| UCataclysmSkillEffects::CannotAct(this) || IsStillRising())
	{
		return false;
	}
	TGuardValue<float> Asked(AskedShotMultiplier, FMath::Max(0.0f, DamageMultiplier));
	AttackTarget(Enemy);
	return true;
}

bool ACataclysmMinion::FireSkillGadgetAtTrapEnemy(AActor* Enemy, float ShotDamageMultiplier)
{
	// AT THAT ENEMY OR NOT AT ALL (J3): none, dead or gone, no shot. A SKILL GADGET ONLY: a machine answers with its own
	// blow, `AnswerWithItsOwnBlow`.
	if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || !IsSkillGadget() || UCataclysmSkillEffects::IsDead(this)
		|| UCataclysmSkillEffects::CannotAct(this))
	{
		return false;
	}
	// NOR AT ONE ITS SKILL DOES NOT REACH FROM HERE (2026-12-23), which it would strike short of. A self buff aims at nobody.
	FCataclysmWeaponSkill Skill;
	if (SkillGadgetsSkill(Skill) && Skill.Shape != ECataclysmSkillShape::SelfBuff && !SkillGadgetReaches(Skill, Enemy))
	{
		return false;
	}

	// ITS SKILL ONCE BY ITS CLOCK'S OWN PATH, AIMED AT THE ENEMY, AT THE ROW'S "MORE" (J2, J6), THE CLOCK LEFT AS IT WAS.
	// AND WHAT IS BOLTED ONTO IT AT THE SAME "MORE".
	TGuardValue<float> Asked(AskedShotMultiplier, FMath::Max(0.0f, ShotDamageMultiplier));
	if (!CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, Enemy, ShotDamageMultiplier))
	{
		return false;
	}
	++SkillGadgetTrapShotsMade;
	return true;
}

float ACataclysmMinion::SkillTrapPullRadiusCmFor(const AActor* Player)
{
	// THE ROW'S METRES, IN CENTIMETRES.
	return FMath::Max(0.0f, SkillTrapFigureOf(Player, TrapPullRadiusStat)) * 100.0f;
}

int32 ACataclysmMinion::PullEnemiesToThisSkillTrap(AActor* Player)
{
	const float PullRadiusCm = SkillTrapPullRadiusCmFor(Player);
	if (PullRadiusCm <= 0.0f || !IsValid(Player))
	{
		return 0;
	}

	// THE LIST TAKEN ONCE, BEFORE THE FIRST IS MOVED: every living enemy within the rolled metres, by the step's measure
	// along the floor, the enemy that set the trap off among them (J8).
	const FVector TrapPlace = GetActorLocation();
	int32 Pulled = 0;
	const TArray<AActor*> Caught = HostilesWithin(PullRadiusCm);
	// SEEN BEFORE THE SKILL GOES OFF: streaks that run in to the trap from as far as it draws (2026-12-23).
	FCataclysmSkillVisuals::PlayForADevice(Player, ECataclysmVisualMoment::DevicePulls, TrapPlace, TrapPlace, PullRadiusCm, 1.0f, nullptr,
										   TypeItsTrapIsDrawnAs());
	// BEFORE THE TRAP'S SKILL STRIKES, so Inversion of the Singularity's tree leaves it a pull (2026-12-22).
	FCataclysmPullRules Rules;
	Rules.bStaysAPull = true;
	Rules.bCatchesOthers = Caught.Num() > 1;
	for (AActor* Each : Caught)
	{
		if (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each))
		{
			continue;
		}
		// TO 1 M FROM THE TRAP, so bodies do not overlap; ONE ALREADY THAT NEAR STAYS, since a pull of nought would be
		// a pull of the whole way. It counts as moved for the Singularity's tree, as one standing at the end of any pull
		// does (2026-12-21).
		const float Gap = static_cast<float>(FVector::Dist2D(TrapPlace, Each->GetActorLocation()));
		if (Gap <= SkillTrapPullsToCm + ReachAllowanceCm)
		{
			UCataclysmSkillEffects::NoteEnemyAlreadyThere(Player, Each);
			continue;
		}
		if (UCataclysmSkillEffects::ApplyPullFrom(Player, Each, TrapPlace, Gap - SkillTrapPullsToCm, Rules))
		{
			++Pulled;
		}
	}
	return Pulled;
}

void ACataclysmMinion::BeginMinionCharge(const FVector& ToPoint, float SpeedCmPerSecond, ECataclysmMinionChargeLays Lays,
										 bool bThroughBodies)
{
	if (SpeedCmPerSecond <= 0.0f || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	// ONE SENT TO CHARGE AS IT RISES IS UP AT ONCE, "as they rise" (Barrow Guard's skill enchantment, DTH-GS-U-4).
	if (IsStillRising())
	{
		StandsReady();
		UCataclysmMinionBodyComponent::StandsAlready(*this);
	}
	MinionChargeStart = GetActorLocation();
	MinionChargeEnd = FVector(ToPoint.X, ToPoint.Y, MinionChargeStart.Z);
	MinionChargeSpeedCmPerSecond = SpeedCmPerSecond;
	MinionChargeLays = Lays;
	bMinionChargeThroughBodies = bThroughBodies;
	MinionChargeTravelledCm = 0.0f;
	MetThisCharge.Reset();
	bMinionCharging = true;
	++MinionChargesBegun;
	FCataclysmSkillVisuals::EndLasting(ChargeLooks);
	if (const UCataclysmSummonSkill* const Raiser = SummonedBy.Get())
	{
		ChargeLooks = Raiser->ShowACharge(*this);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("Minion '%s' charges from %s to %s at %.0f cm/s."), *GetName(),
		   *MinionChargeStart.ToCompactString(), *MinionChargeEnd.ToCompactString(), SpeedCmPerSecond);
}

void ACataclysmMinion::BeginPassesThroughEnemies(float SpeedCmPerSecond, float BeyondCm)
{
	if (SpeedCmPerSecond <= 0.0f)
	{
		return;
	}
	bMakesPasses = true;
	PassSpeedCmPerSecond = SpeedCmPerSecond;
	PassBeyondCm = FMath::Max(0.0f, BeyondCm);
	BeginNextPass();
}

bool ACataclysmMinion::BeginNextPass()
{
	UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this) || IsStillRising())
	{
		return false;
	}
	// THE NEAREST LIVING ENEMY IT WOULD NOTICE, as its brain would choose one (`TargetMode=Nearest` for a shade).
	AActor* Nearest = nullptr;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, this, GetActorLocation(), NoticeRadiusCm))
	{
		if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
		{
			Nearest = Enemy;
			break;
		}
	}
	if (!Nearest)
	{
		return false;
	}
	// THROUGH IT TO `PassBeyondCm` PAST ITS CENTRE, along the line from where the minion stands.
	FVector Way = Nearest->GetActorLocation() - GetActorLocation();
	Way.Z = 0.0f;
	if (!Way.Normalize())
	{
		Way = GetActorForwardVector();
		Way.Z = 0.0f;
		Way = Way.GetSafeNormal();
	}
	BeginMinionCharge(Nearest->GetActorLocation() + Way * PassBeyondCm, PassSpeedCmPerSecond,
					  ECataclysmMinionChargeLays::ItsOwnBlow, /*bThroughBodies=*/true);
	return bMinionCharging;
}

void ACataclysmMinion::AdvanceMinionCharge(float DeltaSeconds)
{
	if (!bMinionCharging && bMakesPasses)
	{
		BeginNextPass();
	}
	if (!bMinionCharging || DeltaSeconds <= 0.0f)
	{
		return;
	}
	// A STUNNED, KNOCKED-DOWN OR PINNED MINION STOPS, as a creature's charge does (`ACataclysmEnemyCharacter`).
	if (UCataclysmSkillEffects::IsDead(this) || UCataclysmSkillEffects::CannotAct(this)
		|| UCataclysmSkillEffects::IsPinned(this))
	{
		EndMinionCharge();
		return;
	}
	float LeftThisFrameCm = MinionChargeSpeedCmPerSecond * DeltaSeconds;
	while (bMinionCharging && LeftThisFrameCm >= SmallestMinionChargeStepCm)
	{
		const float StepCm = FMath::Min(LeftThisFrameCm, LongestMinionChargeStepCm);
		LeftThisFrameCm -= StepCm;
		StepMinionCharge(StepCm);
	}
}

void ACataclysmMinion::StepMinionCharge(float StepCm)
{
	UWorld* World = GetWorld();
	const FVector From = GetActorLocation();
	FVector Way = MinionChargeEnd - From;
	Way.Z = 0.0f;
	const float RemainingCm = static_cast<float>(Way.Size());
	if (!World || RemainingCm <= 1.0f)
	{
		EndMinionCharge();
		return;
	}
	const float ThisStepCm = FMath::Min(StepCm, RemainingCm);

	// THROUGH ENEMIES' BODIES ONLY FOR THE STEP, so nothing else this minion does passes through them.
	if (bMinionChargeThroughBodies)
	{
		SetMovesThroughHostiles(true);
	}
	// AND THROUGH ITS FELLOW MINIONS' AND THRALLS' BODIES, ALSO ONLY FOR THE STEP (ruled 2026-12-19). They rise on one
	// spot, and two commanded bodies otherwise block each other (#2861), which pushed a guard 60 cm aside on its first
	// step and a shade 60 cm up. Walking keeps that blocking.
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const uint8 IgnoredBefore = Capsule ? Capsule->GetMoveIgnoreMask() : static_cast<uint8>(0);
	if (Capsule)
	{
		Capsule->SetMoveIgnoreMask(IgnoredBefore | CommandedBodyMaskBit);
	}
	UCataclysmMovement::MoveWithoutSticking(this, Way / RemainingCm * ThisStepCm);
	if (Capsule)
	{
		Capsule->SetMoveIgnoreMask(IgnoredBefore);
	}
	if (bMinionChargeThroughBodies)
	{
		SetMovesThroughHostiles(false);
	}
	const FVector To = GetActorLocation();
	const float MovedCm = static_cast<float>(FVector::Dist2D(From, To));
	MinionChargeTravelledCm += MovedCm;

	// THE BRAIN DOES NOT STEER IT: its walk is stopped each step, so the path it was following adds nothing.
	if (AAIController* Brain = Cast<AAIController>(GetController()))
	{
		Brain->StopMovement();
	}

	// EACH ENEMY ITS BODY TOUCHES, ONCE A CHARGE: the two bodies' edges meet, measured along the ground.
	const float OwnRadiusCm = UCataclysmTargeting::BodyRadiusOf(this);
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, this, To, OwnRadiusCm + MeetsBodiesWithinCm))
	{
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy)
			|| MetThisCharge.Contains(TWeakObjectPtr<AActor>(Enemy))
			|| FVector::Dist2D(To, Enemy->GetActorLocation()) > OwnRadiusCm + UCataclysmTargeting::BodyRadiusOf(Enemy))
		{
			continue;
		}
		MetThisCharge.Add(Enemy);
		if (const UCataclysmSummonSkill* const Raiser = SummonedBy.Get(); Raiser && MetThisCharge.Num() <= ACataclysmModelLook::MostEnemies)
		{
			Raiser->DrawWhomAChargeMet(*Enemy, Way);
		}
		if (MinionChargeLays == ECataclysmMinionChargeLays::ItsOwnBlow)
		{
			DeliverBlowTo(Enemy, /*DamageFactor=*/1.0f);
		}
		else if (UCataclysmSummonSkill* Raiser = SummonedBy.Get())
		{
			Raiser->LayItsEffectsFromAMinionsCharge(Enemy);
		}
	}

	// A WALL OR PILLAR STOPPED IT, when the step moved it less than half of what it asked; never for a step too short
	// for the engine to move at all (`ShortestStepAWallStopsCm`).
	if (ThisStepCm >= ShortestStepAWallStopsCm && MovedCm < ThisStepCm * 0.5f)
	{
		EndMinionCharge();
	}
}

void ACataclysmMinion::EndMinionCharge()
{
	if (!bMinionCharging)
	{
		return;
	}
	bMinionCharging = false;
	FCataclysmSkillVisuals::EndLasting(ChargeLooks);
	// OUT OF ANY ENEMY'S BODY IT ENDED IN, AND ANY FELLOW'S, back along the line it came.
	StepOutOfBodiesAfterACharge();
	UE_LOG(LogCataclysm, Verbose, TEXT("Minion '%s' charged %.0f cm and met %d."), *GetName(), MinionChargeTravelledCm,
		   MetThisCharge.Num());
}

bool ACataclysmMinion::StepOutOfBodiesAfterACharge()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const float OwnRadiusCm = UCataclysmTargeting::BodyRadiusOf(this);

	// THE BODIES IT MAY NOT END INSIDE: a living enemy's, when it went through them (judgement 1, accepted 2026-12-19),
	// and every other body its summoner commands (ruled 2026-12-19). Touching is not inside, hence the half centimetre.
	TArray<AActor*> Fellows;
	for (AActor* Fellow : UCataclysmCommand::ThingsCommandedBy(Summoner.Get()))
	{
		if (Fellow != this)
		{
			Fellows.Add(Fellow);
		}
	}
	const auto Inside = [this, World, OwnRadiusCm, &Fellows](const FVector& At)
	{
		const auto Overlaps = [&At, OwnRadiusCm](const AActor* Other)
		{
			return IsValid(Other) && !UCataclysmSkillEffects::IsDead(Other)
				&& FVector::Dist2D(At, Other->GetActorLocation())
				< OwnRadiusCm + UCataclysmTargeting::BodyRadiusOf(Other) - 0.5f;
		};
		if (bMinionChargeThroughBodies)
		{
			for (const AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, this, At, OwnRadiusCm + MeetsBodiesWithinCm))
			{
				if (Overlaps(Enemy))
				{
					return true;
				}
			}
		}
		for (const AActor* Fellow : Fellows)
		{
			if (Overlaps(Fellow))
			{
				return true;
			}
		}
		return false;
	};

	const FVector Ended = GetActorLocation();
	const FVector Toward(MinionChargeStart.X - Ended.X, MinionChargeStart.Y - Ended.Y, 0.0f);
	const float LengthCm = static_cast<float>(Toward.Size());
	const FVector Back = LengthCm > 0.0f ? Toward / LengthCm : FVector::ZeroVector;
	for (float WalkedCm = 0.0f; WalkedCm <= LengthCm + 1.0f; WalkedCm += 10.0f)
	{
		const FVector At = Ended + Back * FMath::Min(WalkedCm, LengthCm);
		if (!Inside(At))
		{
			if (WalkedCm > 0.0f)
			{
				SetActorLocation(At, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
				return true;
			}
			return false;
		}
	}
	return false;
}
