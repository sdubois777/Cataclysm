// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "Character/CataclysmSeenBody.h"
#include "AbilitySystem/CataclysmEmptyHand.h"
#include "AbilitySystem/CataclysmNamedTag.h"
#include "AbilitySystem/CataclysmDetonation.h"
// For UCataclysmSelfBuffSkill, which is the one shape that reacts to a kill.
// A base including its own subclass is confined to this .cpp; the header
// knows nothing about it.
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmCastEffect.h"
// For a weapon waiting on its thrower, buried by the thrower's next landed blow (DTH-WND-H-4).
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmChorus.h"
// For announcing a skill once it has been paid for. Issue #41, slice 4.
#include "AbilitySystem/CataclysmCombatEvents.h"
// For the nails a flying shot drives into what it lands on. Issue #2885, the Death Crossbow draft's C1.
#include "AbilitySystem/CataclysmCoffinNails.h"
// For the health cost a character adds to every skill. Issue #970.
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
// For marking a cursed creature so its curse passes on when it dies.
// The Wand's Anathema. Issue #37.
#include "AbilitySystem/CataclysmCurseSpread.h"
// For a curse under which the dying rise. Issue #2885, N5.
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmRisingCurse.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBerserkerStates.h"
#include "AbilitySystem/CataclysmWarCloseLooks.h"
#include "Character/CataclysmKneel.h"
#include "AbilitySystem/CataclysmWarFervour.h"
// For the share of a point-blank skill's blow struck at the allies inside its area. Ruled 2026-10-15.
#include "AbilitySystem/CataclysmAreaShareOnAllies.h"
#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmDeployableSelfBlast.h"
// For refusing a feared character's skill, as the key press refuses it. Issue #1627.
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMadness.h"
// For turning a health cost into Fervour. Issue #954.
#include "AbilitySystem/CataclysmFervour.h"
// For the part of a cost that is taken later instead of now. Issue #991.
#include "AbilitySystem/CataclysmHealthDebt.h"
// For the stack a cost paid soon after the last one builds. Issue #1002.
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmRowAreas.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmSwingBand.h"
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
// For the type a skill's own ground is drawn in. Issue #818.
#include "AbilitySystem/CataclysmGroundEffect.h"
#include "AbilitySystem/CataclysmGroundLook.h"
// For a skill gadget's ground, priced for the gadget's age and stillness. Ruled 2026-10-16, stack 2.
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVoidSpearLook.h"
// For the floor a thrown trap lands on, `FloorSurfaceUnder` (WAR-DAG-S-3, 2026-12-09).
#include "AbilitySystem/CataclysmEffectPlacement.h"
// For the row a W8 trap is given, `RowForItsTrap` (issue #2972, slice WS3).
#include "AbilitySystem/CataclysmWeaponSkills.h"
// For binding together the creatures one throw pinned, so that killing any of
// them frees the rest. The Spear's Skewer. Issue #37.
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmPinnedLine.h"
// For the weapon Buried Fire leaves standing in the ground, which decides both
// how long a plant has been growing hotter and which skills are refused while it
// stands. Issue #1141.
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
// For the persistent geometry a skill leaves: a pit, a wall, a fissure
// or a thicket. Five rows across the Spear and the Warhammer. Issue #37.
#include "AbilitySystem/CataclysmTerrain.h"
#include "EngineUtils.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmUntilOver.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
// For a creature that died while its swing was waiting to connect. Issue #2877.
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
// For a ground zone's skill row and level factor, read when it is laid. Issue #2764, slice 2a.
#include "Character/CataclysmSkillLevels.h"
// For where the player's cursor points, an enemy under it before the floor. Issue #2870.
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
// For the Angelic Wardens a payment under the Edict of Abstinence wakes. 2026-10-23, G7c.
#include "Dungeon/CataclysmDungeonGameMode.h"
// For what "heavily armoured" means, the War Greataxe's Sundering Arc (issue #2972).
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
// For the wait between a swing starting and its blow landing. Issue #1133.
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagsManager.h"
#include "Items/CataclysmItem.h"
#include "HAL/IConsoleManager.h"
#include "AbilitySystem/CataclysmChanceRolls.h"

/**
 * A character's health as a share of its maximum, for the War weapon skills' gated stagger (Executioner's Arc, issue
 * #2972, slice WS4a). NAMED RATHER THAN ANONYMOUS, because a unity build joins .cpp files and their anonymous namespaces
 * with them.
 */
namespace CataclysmSkillTemplateHealth
{
	/** Health over maximum health, in percent from 0 to 100; below nought when it cannot be read. */
	static float ShareOf(const AActor* Who)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		if (!System || !System->HasAttributeSetForAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()))
		{
			return -1.0f;
		}
		return UCataclysmHealthDebt::HealthCountedPercent(System);
	}
}

/**
 * Pins where a skill's rolled damage percent lands between its `DamageRollMin` and `DamageRollMax`, as a share of
 * the way from one to the other: 0 the least, 1 the most. -1, the default, draws uniformly. Issue #2580, [N3]. The
 * same shape as `Cataclysm.RandomDotPick`, so a test can say which figure it expects.
 */
static TAutoConsoleVariable<float> CVarCataclysmSkillDamageRoll(
	TEXT("Cataclysm.SkillDamageRoll"),
	-1.0f,
	TEXT("Pins a rolled skill's damage percent as a share of the way from its DamageRollMin to its DamageRollMax: "
		 "0 the least, 1 the most. -1 draws at random."),
	ECVF_Default);

/**
 * Pins which of its named effects a skill stating `EffectPick=Random` lays, by its place among them. -1, the
 * default, draws each equally likely. Issue #2580, [N4].
 */
static TAutoConsoleVariable<float> CVarCataclysmSkillAilmentRoll(
	TEXT("Cataclysm.SkillAilmentRoll"),
	-1.0f,
	TEXT("Pins the roll of a skill row's AilmentChance, 0-100. -1 rolls normally. 0 lands it whenever there is any chance."),
	ECVF_Default);

/**
 * Pins the draw of a use's aim offset, "Your skills fire up to 15-30 degrees away from where you aim, at random" (D3-4,
 * the new-code drawbacks' slice 1, 2026-12-18): 0 turns the aim by the whole angle one way, 100 by the whole angle the
 * other, 50 not at all. -1, the default, draws at random. See `UCataclysmSkillTemplate::DrawThisUsesAimOffset`.
 */
static TAutoConsoleVariable<float> CVarCataclysmAimOffsetRoll(
	TEXT("Cataclysm.AimOffsetRoll"),
	-1.0f,
	TEXT("Pins the aim offset draw, 0-100: 0 the whole angle one way, 100 the other, 50 none. -1 draws at random."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarCataclysmSkillEffectPick(
	TEXT("Cataclysm.SkillEffectPick"),
	-1,
	TEXT("Pins the effect a skill stating EffectPick=Random lays, by its place among the effects it names. -1 "
		 "draws at random."),
	ECVF_Default);

const TCHAR* UCataclysmSkillTemplate::RandomBuffEffect = TEXT("RandomBuff");

UCataclysmSkillTemplate::UCataclysmSkillTemplate()
{
	// Left at None on the class default. Which slot a skill occupies is decided
	// by the weapon that granted it, not by which template implements it: the
	// same Projectile class fills the Heavy slot for a Staff and the Special
	// slot for a Greataxe. GiveAbilityInSlot stamps it per grant.
	Slot = ECataclysmAbilitySlot::None;
}

bool UCataclysmSkillTemplate::DeliversDamageItself() const
{
	return GetDamagePercent() > 0.0f || Params.GroundPercent > 0.0f;
}

float UCataclysmSkillTemplate::SpendHeldNextUseCharges(
	UCataclysmAbilitySystemComponent* AbilitySystem)
{
	LastNextUseMoreMultiplier = 1.0f;
	LastNextUseIncreasePercent =
		AbilitySystem && DeliversDamageItself()
			? AbilitySystem->SpendNextUseCharges(
				  UCataclysmSkillEffects::IsSpell(SkillTags),
				  &LastNextUseMoreMultiplier)
			: 0.0f;
	return LastNextUseIncreasePercent;
}

const TCHAR* UCataclysmSkillTemplate::SkillFervourSpendStat = TEXT("skill_fervour_spend");
const TCHAR* UCataclysmSkillTemplate::DamagePerSoulFuelFervourStat = TEXT("damage_per_skill_fervour_spent");
const TCHAR* UCataclysmSkillTemplate::AreaPerFiveFervourSpentStat = TEXT("area_of_effect_per_five_fervour_spent");

void UCataclysmSkillTemplate::ApplySkillTagChanges(const TArray<FCataclysmSkillTagChange>& Changes)
{
	const FGameplayTag Spent = SpentFervourTag();
	const bool bSpent = Spent.IsValid() && SkillTags.HasTagExact(Spent);
	if (!bSkillTagsStamped)
	{
		StampedSkillTags = SkillTags;
		if (bSpent)
		{
			StampedSkillTags.RemoveTag(Spent);
		}
		bSkillTagsStamped = true;
	}
	SkillTags = UCataclysmStatPipeline::EffectiveSkillTags(StampedSkillTags, Changes);
	if (bSpent)
	{
		SkillTags.AddTag(Spent);
	}
}

FGameplayTag UCataclysmSkillTemplate::SpentFervourTag()
{
	// KEPT ONLY ONCE IT HAS BEEN FOUND (`FCataclysmNamedTag`), and not in a plain static, for the reason `CommitAndBegin`
	// gives for its own tags: a static filled before the tag table loaded would hold an invalid tag for the life of the
	// process.
	static const FCataclysmNamedTag Named(TEXT("Use.SpentFervour"));
	return Named.Get();
}

bool UCataclysmSkillTemplate::SoulFuelReaches() const
{
	const ECataclysmAbilitySlot Designed = GetDesignedSlot();
	// "OTHER THAN MOVEMENT SKILLS", the basic attack (no cooldown in any case), and an Ultimate (ruling 1).
	if (Designed == ECataclysmAbilitySlot::Movement || Designed == ECataclysmAbilitySlot::Ultimate
		|| Designed == ECataclysmAbilitySlot::BasicAttack)
	{
		return false;
	}
	// A ROW THAT ALREADY HOLDS OR SPENDS FERVOUR: Cold Blood and Requiem (ruling 2, issue #2937).
	if (Params.bHoldsFervour || Params.bSpendsAllFervour)
	{
		return false;
	}
	// "THAT HAVE A COOLDOWN": the skill's own, before any reduction.
	return GetBaseCooldown() > 0.0f;
}

const TCHAR* UCataclysmSkillTemplate::SoulBarrageSpendPercentStat = TEXT("projectile_skill_fervour_spend_percent");

const TCHAR* UCataclysmSkillTemplate::UltimateCooldownResetFervourCostStat =
	TEXT("ultimate_cooldown_reset_fervour_cost");

float UCataclysmSkillTemplate::SpendReapAgain(UCataclysmAbilitySystemComponent* AbilitySystem)
{
	if (!AbilitySystem || GetDesignedSlot() != ECataclysmAbilitySlot::Ultimate
		|| !AbilitySystem->HasAttributeSetForAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()))
	{
		return 0.0f;
	}
	const float Cost = AbilitySystem->StatForSkill(FName(UltimateCooldownResetFervourCostStat), SkillTags, 0.0f);
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const float Held = AbilitySystem->GetNumericAttribute(Pool);
	// "IF ABLE": the whole cost or nothing, so a pool short of it keeps what it holds and the cooldown runs.
	if (Cost <= 0.0f || Held < Cost)
	{
		return 0.0f;
	}
	const FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("reap again"));
	AbilitySystem->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -Cost);
	const float Spent = FMath::Max(0.0f, Held - AbilitySystem->GetNumericAttribute(Pool));

	// A SPEND LIKE SOUL FUEL'S, recorded as `SpendSoulFuel` records one.
	AbilitySystem->NoteResourceConsumed(Spent, &SkillTags);
	AbilitySystem->NoteFervourSpent(Spent, &SkillTags);
	FCataclysmWarFervour::NoteFervourSpentOrDrained(AbilitySystem, Spent);

	// AND THE COOLDOWN THIS USE STARTED, CLEARED as a reset clears one (`RollAndResetCooldowns`): its charges refilled,
	// then every effect granting the Ultimate key's cooldown tag removed.
	const FGameplayTagContainer Clearing =
		AbilitySystem->CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot::Ultimate);
	AbilitySystem->RefillSkillCharges(Clearing);
	const int32 Cleared = Clearing.IsEmpty() ? 0 : AbilitySystem->RemoveActiveEffectsWithGrantedTags(Clearing);
	UE_LOG(LogCataclysm, Log, TEXT("REAP AGAIN: '%s' spent %.0f Fervour of %.0f held and cleared %d cooldown(s)."),
		   *SkillName, Spent, Held, Cleared);
	return Spent;
}

float UCataclysmSkillTemplate::SpendSoulBarrage(UCataclysmAbilitySystemComponent* AbilitySystem)
{
	// "A MELEE SKILL SPENDS NOTHING", and neither does a skill whose own row holds or spends all its Fervour, as Soul Fuel
	// skips them (ruling 2, issue #2937).
	if (!AbilitySystem || !SoulBarrageReaches() || Params.bHoldsFervour || Params.bSpendsAllFervour
		|| !AbilitySystem->HasAttributeSetForAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()))
	{
		return 0.0f;
	}
	const float Percent =
		FMath::Clamp(AbilitySystem->StatForSkill(FName(SoulBarrageSpendPercentStat), SkillTags, 0.0f), 0.0f, 100.0f);
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const float Held = AbilitySystem->GetNumericAttribute(Pool);
	const float Spend = FMath::Max(0.0f, Held) * Percent / 100.0f;
	if (Spend <= 0.0f)
	{
		return 0.0f;
	}
	const FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("soul barrage"));
	AbilitySystem->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -Spend);
	const float Spent = FMath::Max(0.0f, Held - AbilitySystem->GetNumericAttribute(Pool));

	// A SPEND LIKE SOUL FUEL'S, recorded as `SpendSoulFuel` records one.
	AbilitySystem->NoteResourceConsumed(Spent, &SkillTags);
	AbilitySystem->NoteFervourSpent(Spent, &SkillTags);
	FCataclysmWarFervour::NoteFervourSpentOrDrained(AbilitySystem, Spent);
	UE_LOG(LogCataclysm, Log, TEXT("SOUL BARRAGE: '%s' spent %.1f Fervour of %.1f held (%.0f%%)."), *SkillName, Spent,
		   Held, Percent);
	return Spent;
}

float UCataclysmSkillTemplate::SpendSoulFuel(UCataclysmAbilitySystemComponent* AbilitySystem)
{
	if (!AbilitySystem || !SoulFuelReaches()
		|| !AbilitySystem->HasAttributeSetForAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()))
	{
		return 0.0f;
	}
	const float Most = AbilitySystem->StatForSkill(FName(SkillFervourSpendStat), SkillTags, 0.0f);
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const float Held = AbilitySystem->GetNumericAttribute(Pool);
	// "UP TO": what is held when it is less, so an empty pool spends nothing and the use goes on.
	const float Spend = FMath::Min(FMath::Max(0.0f, Most), FMath::Max(0.0f, Held));
	if (Spend <= 0.0f)
	{
		return 0.0f;
	}
	const FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("soul fuel"));
	AbilitySystem->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -Spend);
	const float Spent = FMath::Max(0.0f, Held - AbilitySystem->GetNumericAttribute(Pool));

	// A SPEND LIKE A COST, recorded as `ApplyCost` records one: Spent Breath, Feast, Soul Furnace and the rest of the
	// limb hear it with this skill's tags.
	AbilitySystem->NoteResourceConsumed(Spent, &SkillTags);
	AbilitySystem->NoteFervourSpent(Spent, &SkillTags);
	FCataclysmWarFervour::NoteFervourSpentOrDrained(AbilitySystem, Spent);
	UE_LOG(LogCataclysm, Log, TEXT("SOUL FUEL: '%s' spent %.0f Fervour of %.0f held (at most %.0f)."), *SkillName, Spent,
		   Held, Most);
	return Spent;
}

const TCHAR* UCataclysmSkillTemplate::SnareBankedWispsMostStat = TEXT("snare_banked_wisps_most");

int32 UCataclysmSkillTemplate::SnareBanksUpTo() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<const UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0, FMath::FloorToInt(
					  Mine->StatForSkill(FName(SnareBankedWispsMostStat), SkillTags, 0.0f) + KINDA_SMALL_NUMBER))
				: 0;
}

float UCataclysmSkillTemplate::SoulFuelIncreasePercent(const UCataclysmAbilitySystemComponent* AbilitySystem,
													   float Spent) const
{
	if (!AbilitySystem || Spent <= 0.0f)
	{
		return 0.0f;
	}
	const float PerFervour = AbilitySystem->StatForSkill(FName(DamagePerSoulFuelFervourStat), SkillTags, 0.0f);
	return FMath::Max(0.0f, PerFervour) * FMath::FloorToFloat(Spent);
}

void UCataclysmSkillTemplate::MarkTheUseAsSpendingFervour()
{
	const FGameplayTag Mark = SpentFervourTag();
	if (!Mark.IsValid())
	{
		return;
	}
	if (FervourSpentByThisUse > 0.0f)
	{
		SkillTags.AddTag(Mark);
	}
	else
	{
		SkillTags.RemoveTag(Mark);
	}
}

float UCataclysmSkillTemplate::GetDamagePercent() const
{
	// THE SKILL'S OWN FIGURE FIRST, AND THAT ORDER IS THE WHOLE POINT.
	// A slot is a key: any skill may go in any slot, so a skill taking its
	// damage from whichever key it was put on would be worth 250% of weapon
	// damage on the right mouse button and 400% on R. Decided 2026-08-22;
	// see docs/DECISIONS.md and issue #836.
	//
	// AND A SKILL THAT ROLLS ITS DAMAGE ANSWERS WHAT THIS USE DREW. Issue #2580, [N3]. The generator refuses a row
	// stating a roll and a Damage Percent both, so the roll stands in for the column. Before the first use there is
	// no draw, and the middle of the range is answered: the figure a reader of the skill bar expects on average.
	if (Params.RollsItsDamage())
	{
		return RolledDamagePercent >= 0.0f
			? RolledDamagePercent
			: 0.5f * (Params.DamageRollMin + Params.DamageRollMax);
	}
	if (DamagePercentOverride >= 0.0f)
	{
		return DamagePercentOverride;
	}

	// AN AURA DEALS ONLY THE DAMAGE ITS ROW STATES, AND NOTHING WHEN IT STATES NONE. Ruled by the owner on 2026-11-24,
	// issue #2875, "No damage unless stated (Recommended)": an aura deals damage only if its description says so. Until
	// then this fell through to the slot below, and five Aura-slot rows whose sentences mention no damage -- Exposing
	// Light, Miasma, Pall of Ending, Unreason, Gnawing Want -- dealt the slot's 25% of weapon damage a second to
	// everything in 10 metres, and Undertow (a Corrupted Stalker's own since 2026-12-22) its 150% every six seconds.
	// Each is now its effect alone: the poison, the curse, the pull, the ally bonus. An aura that deals damage states
	// it in its row's Damage Percent, as Conflagration states its 10% a second (#2869) and Living Pyre its 66.67% a
	// pulse, the Ultimate's 400% spread over its six pulses (ruled 2026-11-24 on #2875).
	//
	// THE SHAPE AND NOT THE SLOT, so the rule holds for an aura on any key and for Living Pyre, an aura made for the
	// Ultimate slot. A Support aura's slot figure was already nought, so nothing changes for those four.
	if (Shape() == ECataclysmSkillShape::Aura)
	{
		return 0.0f;
	}

	// THE SLOT'S FIGURE WHEN THE SKILL STATES NONE, which is the ordinary case
	// and not a fault: most rows of `game/Data/WeaponSkills.csv` state no
	// figure of their own and take their slot's. This said "every skill in the
	// game" took the fallback, and that stopped being true with issue #1155,
	// which wrote the figure on the rows whose descriptions state one -- so
	// the branch above is not dead code; it decides the damage of every skill
	// that states a percentage, the two hardest Ultimates among them. Issue
	// #1243.
	const UDataTable* Table = UCataclysmSkillSlots::LoadGeneratedTable();
	const FCataclysmSkillSlotNumbers Numbers =
		UCataclysmSkillSlots::NumbersFor(Table, GetDesignedSlot());
	return Numbers.bFound ? Numbers.DamagePercent : 0.0f;
}

bool UCataclysmSkillTemplate::DrawsItsOwnEffects() const
{
	return FCataclysmSkillVisuals::HasOwn(LooksAs());
}

namespace CataclysmSkillTemplateFile
{
	/**
	 * A look that is seen so much later than its blow fell: a trap that a thrown body sets off, seen as that body lands. HELD BY THE USER'S BODY AND NOT BY THE
	 * SKILL (`ShowLater`): what a trap casts is taken from its player as its cast ends (`UCataclysmTriggeredSkill::Trigger`), so that by then no skill is left
	 * to ask, and the dust and the blood of such a trap were never seen. What was on a body is left out when that body is gone by then.
	 */
	void PlayLater(AActor* User, float Later, FName Row, ECataclysmVisualMoment What, FName Type, const FCataclysmVisualPlace& Where)
	{
		UWorld* const World = User ? User->GetWorld() : nullptr;
		if (!World)
		{
			return;
		}
		FTimerHandle Then;
		World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(User,
			[By = TWeakObjectPtr<const AActor>(User), Row, Type, What, Where, bOnABody = Where.Body != nullptr, Its = TWeakObjectPtr<const AActor>(Where.Body)]()
			{
				FCataclysmVisualPlace Seen = Where;
				Seen.Body = Its.Get();
				if (By.IsValid() && (!bOnABody || Seen.Body))
				{
					FCataclysmSkillVisuals::Play(By.Get(), Row, What, Type, Seen);
				}
			}), Later, /*bLoop=*/false);
	}

	/**
	 * What a blow leaves on a body (`UCataclysmSkillTemplate::WhatItsBlowLeavesOn`), at once or so much later. HELD BY THE USER'S BODY TOO, and for the same
	 * reason: until 2026-12-30 the skill held it, and an Impaler that Cavalry Charge's slam set off showed neither the stake through the foot nor the bleeding.
	 */
	void MarkLater(AActor* User, float Later, AActor& Struck, TFunction<void(AActor&)>&& Marks)
	{
		UWorld* const World = User ? User->GetWorld() : nullptr;
		if (!World || !Marks)
		{
			return;
		}
		if (Later <= 0.0f)
		{
			Marks(Struck);
			return;
		}
		FTimerHandle Then;
		World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(User, [Its = TWeakObjectPtr<AActor>(&Struck), Leaves = MoveTemp(Marks)]()
		{
			if (Its.IsValid())
			{
				Leaves(*Its);
			}
		}), Later, /*bLoop=*/false);
	}
}

void UCataclysmSkillTemplate::DrawOnTheStruck(TConstArrayView<AActor*> Struck, const FVector& StrikesAt, const FVector& Past) const
{
	if (!Avatar() || !DrawsItsOwnEffects())
	{
		return;
	}
	// THE REST ARE NOT ASKED FOR AT ALL, so a blow on forty costs what one on twelve does.
	const UWorld* const World = GetWorld();
	const int32 Kept = World && World->GetTimeSeconds() == PlacesKeptAtSeconds ? PlacesKeptForAnotherCentre : 0;
	// ASKED ONCE FOR THE BLOW and not once for each one struck: a basic attack strikes up to twelve, twice a second.
	const FCataclysmGroundLookRow* const Ground = ACataclysmGroundLook::RowFor(LooksAs());
	const bool bDentsTheFloor = Ground && Ground->UnderTheStruckCm > 0.0f;
	for (const AActor* One : CataclysmSkillVisualRows::NearestOf(Struck, StrikesAt, CataclysmSkillVisualRows::StruckAtOnce - Kept))
	{
		// WHERE IT IS SEEN: a blow that pushes has moved the enemy already, and its body has yet to follow.
		const FVector Seen = FCataclysmBodySlide::SeenAt(*One);
		DrawItsOwnEffects(ECataclysmVisualMoment::Hit, Seen, Seen + Past, One);
		// AND THE FLOOR DENTS UNDER IT, for a blow whose row says so (Haymaker): where it stood, and under nobody when the blow met nobody.
		if (bDentsTheFloor)
		{
			ACataclysmGroundLook::OpenUnderTheStruck(*Avatar(), LooksAs(), Seen, Seen - StrikesAt, TypeItsEffectsAreDrawnAs());
		}
		// AND THE SPARKS OF HEAVY ARMOR, away from whoever struck it.
		if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::OnHeavyArmour) && UCataclysmEnemyStrength::IsHeavilyArmoured(One))
		{
			FCataclysmVisualPlace Place;
			Place.At = Seen;
			Place.Toward = Place.At + (Place.At - StrikesAt).GetSafeNormal2D() * 100.0;
			Place.Body = One;
			Place.bFromADevice = CastingDevice() != nullptr;
			Place.Strength = HowMuchTheArmourTakes();
			// AS LATE AS THE BLOW ITSELF IS SEEN, for a trap that a thrown body sets off.
			if (const ACataclysmMinion* const Device = CastingDevice(); Device && Device->NextSetOffIsSeenLaterSeconds > 0.0f)
			{
				CataclysmSkillTemplateFile::PlayLater(Avatar(), Device->NextSetOffIsSeenLaterSeconds, LooksAs(), ECataclysmVisualMoment::OnHeavyArmour,
													  TypeItsEffectsAreDrawnAs(), Place);
				continue;
			}
			FCataclysmSkillVisuals::Play(Avatar(), LooksAs(), ECataclysmVisualMoment::OnHeavyArmour, TypeItsEffectsAreDrawnAs(), Place);
		}
	}
}

void UCataclysmSkillTemplate::DrawOnWhomItLanded(TConstArrayView<AActor*> Struck, const FVector& StrikesAt) const
{
	TArray<AActor*> Landed;
	for (AActor* const One : Struck)
	{
		if (IsValid(One) && BlowLandedOn(One))
		{
			Landed.Add(One);
		}
	}
	DrawOnTheStruck(Landed, StrikesAt);
}

void UCataclysmSkillTemplate::DrawTheFireTaken(TConstArrayView<AActor*> From, int32 Most) const
{
	if (From.IsEmpty() || !Avatar() || !DrawsItsOwnEffects())
	{
		return;
	}
	const FVector Into = CastOrigin();
	for (const AActor* One : CataclysmSkillVisualRows::NearestOf(From, Into, Most))
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::FireTaken, One->GetActorLocation(), Into, One);
	}
}

void UCataclysmSkillTemplate::DrawFireLeaping(const FVector& From, const AActor& To) const
{
	if (Avatar() && DrawsItsOwnEffects())
	{
		DrawAsAnyStrike(ECataclysmVisualMoment::FireLeaps, From, To.GetActorLocation(), 0.0f, &To);
	}
}

ECataclysmMovementPart UCataclysmSkillTemplate::BeginsWithMovement() const
{
	// THROWN AND NOT LAID AT THE FEET: another movement of the arm, for a skill that has one.
	const bool bThrown = (Params.bPlacesTrap && TrapThrownCm() > 0.0f) || (Params.LeavesGround() && BuffGroundThrownCm() > 0.0f);
	return bThrown && FCataclysmSkillMovements::Find(LooksAs(), ECataclysmMovementPart::Otherwise, 0) ? ECataclysmMovementPart::Otherwise
																									  : ECataclysmMovementPart::Start;
}

ECataclysmMovementPart UCataclysmSkillTemplate::EndsWithMovement() const
{
	return ECataclysmMovementPart::End;
}

void UCataclysmSkillTemplate::DrawASweep(const FVector& At, const FVector& Toward, float RadiusCm, bool bAllRound) const
{
	DrawAsAnyStrike(bAllRound ? ECataclysmVisualMoment::AllRound : ECataclysmVisualMoment::HalfRound, At, Toward, RadiusCm);
}

void UCataclysmSkillTemplate::DrawAnAddedStrike(const FVector& At, const FVector& Toward, float RadiusCm, bool bAlongALine) const
{
	// NOT FOR ONE THAT SHOWS HOW IT REACHES EACH OF THEM (`DrawWhomAnAddedStrikeHit`): a ring as wide would say that everybody in it is struck.
	if (Avatar() && DrawsItsOwnEffects() && (bAlongALine || !FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::ReachesOut)))
	{
		DrawAsAnyStrike(bAlongALine ? ECataclysmVisualMoment::LineAhead : ECataclysmVisualMoment::AllRound, At, Toward, RadiusCm);
	}
}

void UCataclysmSkillTemplate::DrawAnAddedStep(const FVector& From, const AActor& Struck) const
{
	if (!Avatar() || !DrawsItsOwnEffects())
	{
		return;
	}
	const FVector There = FCataclysmBodySlide::SeenAt(Struck);
	DrawItsOwnEffects(ECataclysmVisualMoment::Way, From, Avatar()->GetActorLocation(), &Struck);
	if (!DrawAMarkOn(Struck))
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Hit, There, There, &Struck);
	}
}

bool UCataclysmSkillTemplate::ShowsWhomItStrikes() const
{
	return DrawsItsOwnEffects()
		&& (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Hit)
			|| FCataclysmSkillVisuals::HasForAnyStrike(Avatar(), ECataclysmVisualMoment::StruckAgain, TypeItsEffectsAreDrawnAs()));
}

bool UCataclysmSkillTemplate::DrawAMarkOn(const AActor& Struck) const
{
	return Avatar() && DrawsItsOwnEffects() && !FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Hit)
		&& FCataclysmSkillVisuals::PlayForAnyStrike(Avatar(), ECataclysmVisualMoment::StruckAgain, FCataclysmBodySlide::SeenAt(Struck), CastOrigin(),
													0.0f, &Struck, TypeItsEffectsAreDrawnAs());
}

void UCataclysmSkillTemplate::DrawWhomAnAddedStrikeHit(TConstArrayView<AActor*> Struck, const FVector& At) const
{
	if (Avatar() && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::ReachesOut))
	{
		// ONE BLADE BREAKS OFF, and its splinters go on from there to each: toward the nearest, half the way to it and no farther out than half the whip.
		const FVector Turns = WhereItReachesOutFrom(At);
		const TArray<const AActor*> Nearest = CataclysmSkillVisualRows::NearestOf(Struck, Turns, CataclysmSkillVisualRows::StruckAtOnce);
		if (!Nearest.IsEmpty())
		{
			constexpr double FarthestOutCm = 350.0;
			const FVector To = FCataclysmBodySlide::SeenAt(*Nearest[0]) - Turns;
			const FVector Breaks = Turns + To.GetSafeNormal() * FMath::Min(To.Size() * 0.5, FarthestOutCm);
			for (const AActor* const One : Nearest)
			{
				DrawItsOwnEffects(ECataclysmVisualMoment::ReachesOut, Breaks, FCataclysmBodySlide::SeenAt(*One), One);
			}
		}
	}
	if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Hit))
	{
		DrawOnTheStruck(Struck, At);
		return;
	}
	for (const AActor* One : CataclysmSkillVisualRows::NearestOf(Struck, At, CataclysmSkillVisualRows::StruckAtOnce))
	{
		DrawAMarkOn(*One);
	}
}

bool UCataclysmSkillTemplate::DrawWhatBurstOut(const AActor& Struck, const FVector& Stood) const
{
	if (!Avatar() || !DrawsItsOwnEffects() || !FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Rupture))
	{
		return false;
	}
	DrawItsOwnEffects(ECataclysmVisualMoment::Rupture, Stood, Stood, &Struck);
	return true;
}

FTimerHandle UCataclysmSkillTemplate::ShowLater(float InSeconds, TFunction<void()>&& Shows) const
{
	FTimerHandle Then;
	AActor* const Body = Avatar();
	if (UWorld* const World = Body ? Body->GetWorld() : nullptr)
	{
		World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(Body,
			[Skill = TWeakObjectPtr<const UCataclysmSkillTemplate>(this), What = MoveTemp(Shows)]()
			{
				if (Skill.IsValid() && Skill->Avatar())
				{
					What();
				}
			}), InSeconds, /*bLoop=*/false);
	}
	return Then;
}

void UCataclysmSkillTemplate::ShowWhomARowPushed(AActor& Pushed, const FVector& Stood) const
{
	const float Later = SecondsUntilTheBodyIsThere();
	FCataclysmBodySlide::Wait(&Pushed, Later);
	if (Later > 0.0f)
	{
		ShowLater(Later, [this, Slides = TWeakObjectPtr<AActor>(&Pushed), Stood]()
		{
			if (Slides.IsValid())
			{
				DrawItsPush(*Slides, Stood);
			}
		});
	}
	else
	{
		DrawItsPush(Pushed, Stood);
	}
	// A BOSS THAT CANNOT BE PUSHED does not slide, and so neither lies down.
	if (FCataclysmSkillBodies::KicksOffTheirFeet(LooksAs()) && DrawsItsOwnEffects())
	{
		// NO KNEE WHILE IT LIES ON ITS BACK.
		const float Lies = FCataclysmBodySlide::Tip(&Pushed, Stood);
		FCataclysmKneel::NotBefore(Cast<ACharacter>(&Pushed), Lies);
		if (Lies > 0.0f)
		{
			FCataclysmKneel::Refresh(Cast<ACharacter>(&Pushed));
		}
	}
}

void UCataclysmSkillTemplate::DrawAnObeyedBlow(const AActor& Striker, const AActor& Struck) const
{
	DrawItsOwnEffects(ECataclysmVisualMoment::Ordered, Striker.GetActorLocation(), Struck.GetActorLocation(), &Struck);
}

void UCataclysmSkillTemplate::DrawAsAnyStrike(ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward, float RadiusCm,
											  const AActor* Body) const
{
	FCataclysmVisualPlace Place;
	Place.At = At;
	Place.Toward = Toward;
	Place.RadiusCm = RadiusCm;
	Place.Body = Body;
	Place.bFromADevice = CastingDevice() != nullptr;
	Place.Strength = HowFullItsBlowIs();
	const FName Type = TypeItsEffectsAreDrawnAs();
	FCataclysmSkillVisuals::Play(Avatar(),
								 FCataclysmSkillVisuals::HasFor(LooksAs(), Moment)
									 ? LooksAs()
									 : FCataclysmSkillVisuals::ForType(FCataclysmSkillVisuals::AnyStrike, Type),
								 Moment, Type, Place);
}

bool UCataclysmSkillTemplate::DrawTheStrikeAt(const FVector& At, float RadiusCm) const
{
	if (!Avatar() || !DrawsItsOwnEffects())
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = At;
	Place.Toward = At;
	Place.RadiusCm = RadiusCm;
	Place.bFromADevice = CastingDevice() != nullptr;
	// NOT A WALL'S: what bursts out as one rises is drawn along its line, and there is no wall there.
	const FCataclysmGroundLookRow* const Ground = ACataclysmGroundLook::RowFor(LooksAs());
	const bool bBreaksTheGround =
		Ground && Ground->Material && !Ground->bOnlyWhereItsLooksSay && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Ground);
	if (bBreaksTheGround || FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Arrive))
	{
		FCataclysmSkillVisuals::Play(Avatar(), LooksAs(), bBreaksTheGround ? ECataclysmVisualMoment::Ground : ECataclysmVisualMoment::Arrive,
									 TypeItsEffectsAreDrawnAs(), Place);
		if (bBreaksTheGround)
		{
			ACataclysmGroundLook::OpenForAWhile(*Avatar(), LooksAs(), At, RadiusCm, TypeItsEffectsAreDrawnAs());
		}
		return true;
	}
	DrawASweep(At, At, RadiusCm, /*bAllRound=*/true);
	return true;
}

namespace
{
	/** A gadget's shot is drawn as a greater one from half as much damage again: the overcharged shot does two to four times it. */
	constexpr float GreaterShotIsSeenFrom = 1.5f;
	constexpr float GreaterShotIsLargerBy = 1.7f;
	/** Unchained Fury: the knuckles land a third larger. */
	constexpr float FuryIsLargerBy = 1.35f;

	/** Whether a trap or a gadget of this damage type shows itself beside a skill's own line too: the Void's opens an eye whatever it casts. */
	bool ADeviceAlwaysShowsItself(FName DamageType)
	{
		return DamageType == FName(TEXT("Void"));
	}
}

void UCataclysmSkillTemplate::DrawItsOwnEffects(ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward,
												const AActor* Body, bool bByItself, float Seconds) const
{
	// NOTHING AT THE PLAYER'S BODY FOR A BUFF A GADGET HOLDS ROUND ITSELF, which its ring shows.
	if (Params.bHeldByItsGadget)
	{
		return;
	}
	FCataclysmVisualPlace Place;
	Place.At = At;
	Place.Toward = Toward;
	Place.RadiusCm = ScaledRadiusCm();
	Place.Body = Body;
	// CAST BY A TRAP OR A GADGET, it does not follow the player's blade, and it takes its place among many cast in one frame.
	const ACataclysmMinion* const Device = CastingDevice();
	// A BLOW IS SEEN ON THE SIDE IT CAME FROM, and one that pulls goes with the body it pulls (`FCataclysmVisualPlace::StruckFrom`).
	if (Moment == ECataclysmVisualMoment::Hit && Body && Body != Avatar() && Avatar())
	{
		Place.StruckFrom = WhereItsBlowComesFrom();
	}
	const bool bGreater = Device && FreeRepeatDamageShare >= GreaterShotIsSeenFrom;
	Place.bFromADevice = Device != nullptr;
	// A TRAP THAT A FALLING BODY SETS OFF is seen to go off as that body lands (`ACataclysmMinion::NextSetOffIsSeenLaterSeconds`). ITS PLACE IS TAKEN NOW: the
	// trap may be gone by then.
	const float Later = Device ? Device->NextSetOffIsSeenLaterSeconds : 0.0f;
	const auto Draw = [this, Later](ECataclysmVisualMoment What, const FCataclysmVisualPlace& Where)
	{
		const FName Row = LooksAs(), Type = TypeItsEffectsAreDrawnAs();
		if (Later <= 0.0f)
		{
			FCataclysmSkillVisuals::Play(Avatar(), Row, What, Type, Where);
			return;
		}
		CataclysmSkillTemplateFile::PlayLater(Avatar(), Later, Row, What, Type, Where);
	};
	Place.bLaterBlow = bRepeatsTheUse;
	Place.bDragsToItself = Moment == ECataclysmVisualMoment::Arrive && FromWornRows(PullsToWhereItBurstsStat) > 0.0f;
	// THE RULE'S OWN QUESTION (`bToItsArrival` where a movement skill lands): where an enemy ends does not tell it, for a wall may stop it on its way.
	Place.bDragsToItsArrival = (Moment == ECataclysmVisualMoment::Arrive || Moment == ECataclysmVisualMoment::Dragged) && Params.bPullsToStart
		&& FromWornRows(UCataclysmMovementSkill::PullsToItsArrivalStat) > 0.0f;
	Place.bByItself = bByItself;
	Place.Seconds = Seconds;
	Place.bFromACopy = bFreeRepeatHasOrigin && !Device;
	Place.TimesAsLarge = bGreater && Moment == ECataclysmVisualMoment::Hit ? GreaterShotIsLargerBy : 1.0f;
	// RIP AWAY'S EYE (VOI-FST-S-1): torn out by a blow that is certain to madden, which is all its row states. A BOSS LOSES ONE TOO, though it
	// does not go mad: a judgement, because the sentence says the eye first and leaves only the madness off.
	Place.bTearsSomethingOut = Moment == ECataclysmVisualMoment::Hit && Body && Body != Avatar()
		&& FromWornRows(TEXT("madness_chance")) >= 100.0f;
	// AND A HEAD, off one that was nearly dead when the blow struck it (Executioner's Arc).
	Place.bTearsSomethingOut |= Moment == ECataclysmVisualMoment::Eaten && NearlyDeadBefore.Contains(Body);
	// NOR DOES ONE A CLONE, A SHADOW OR A FIGURE MAKES: only the player's own movement tells which side the blade came from.
	const ACataclysmCharacterBase* const Player = bFreeRepeatHasOrigin ? nullptr : Cast<ACataclysmCharacterBase>(Avatar());
	if (const ACataclysmPlayerCharacter* const Wild = Moment == ECataclysmVisualMoment::Hit ? Cast<ACataclysmPlayerCharacter>(Player) : nullptr;
		Wild && Wild->BasicOfWhatLasts(LooksAs()))
	{
		// EVERY BLOW OF A FURY THAT SWINGS THE BASIC ATTACK WIDE is a larger one (Unchained Fury).
		Place.TimesAsLarge *= FuryIsLargerBy;
	}
	Place.bFromTheLeft = Moment == ECataclysmVisualMoment::Way && Player && Player->BladeCameFromTheLeft(LooksAs());
	Place.bMirrored = Moment == ECataclysmVisualMoment::Way && Player && Player->StruckWithTheLeft(LooksAs());
	// THE BLOW OF A SWING THAT SHOWS A BAND LIES ALONG THE BLADE'S WAY, and what flies on goes that way. Its effects are made for a cut from
	// the right; for one that crosses from the left the sides change places. The left hand's blow is the same clip mirrored.
	if (Moment == ECataclysmVisualMoment::Hit && Player && FCataclysmSwingLook::HasFor(LooksAs()))
	{
		Place.bMirrored = Player->BladeCameFromTheLeft(LooksAs()) != Player->StruckWithTheLeft(LooksAs());
	}
	Place.Strength = HowFullItsBlowIs();
	// AS FULL AS THE HEALTH THE BLOW GAINS FROM IS EMPTY (Searing Hook: "bigger when you are wounded").
	if (Moment == ECataclysmVisualMoment::Way && UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("HealthMissing")))
	{
		const UAbilitySystemComponent* const Mine = GetAbilitySystemComponentFromActorInfo();
		const float Most = Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
		const float Now = Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
		Place.Strength = Most > 0.0f ? FMath::Clamp(1.0f - Now / Most, 0.0f, 1.0f) : 0.0f;
	}
	// THE USER'S BODY DOES NOTHING when a device casts it, so what is drawn on that body as it does is the device's.
	const bool bTheDeviceDoesIt = Device && Moment == ECataclysmVisualMoment::Cast;
	// AND A TRAP THAT GOES OFF IN A WAY OF ITS OWN (a wire that whips in, a pot of knives) shows that, and neither its skill's stroke nor the common sign.
	const bool bItsOwnWay = Device && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::AtTheDevice);
	if (!bTheDeviceDoesIt && !(bItsOwnWay && Moment == ECataclysmVisualMoment::Way))
	{
		Draw(Moment, Place);
	}
	if (Device && DrawsItsOwnEffects())
	{
		// WHERE THE DEVICE STANDS, and not `CastOrigin`, which for a trap that strikes round its enemy is that enemy's place.
		const FVector Top = Device->GetActorLocation() + FVector(0.0, 0.0, Device->GetSimpleCollisionHalfHeight() * 0.5);
		const bool bToEach = bItsOwnWay && FCataclysmSkillVisuals::IsALine(LooksAs(), ECataclysmVisualMoment::AtTheDevice);
		if (bItsOwnWay && ((Moment == ECataclysmVisualMoment::Way && !bToEach) || (Moment == ECataclysmVisualMoment::Hit && bToEach && Body)))
		{
			FCataclysmVisualPlace Off = Place;
			Off.TimesAsLarge = 1.0f;
			Off.Body = nullptr;
			Off.At = bToEach ? Top : Device->GetActorLocation();
			// TO THE MIDDLE OF THE BODY THAT IS SEEN: a lash to a hound ended 41 cm over that.
			Off.Toward = bToEach ? FCataclysmSeenBody::MiddleAt(*Body) : Off.At + Device->GetActorForwardVector() * 100.0;
			// A POT HOPS OVER TO THE ENEMY IT STRIKES ROUND, up to three metres beside it, and bursts there: the ruling of 2026-11-28 centers the blow on
			// whoever set it off, and drawn at the trap the circle was not the one that strikes. A wheel and a wire stay where they are.
			if (!bToEach && Device->IsTrap() && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::HopsOut))
			{
				FCataclysmVisualPlace Hole = Off;
				Hole.Toward = At;
				Hole.Strength = FVector::Dist2D(Hole.At, At) > FCataclysmSkillVisuals::ShortestLineCm ? 1.0f : 0.0f;
				Off.At = At;
				Off.Toward = At + Device->GetActorForwardVector() * 100.0;
				Draw(ECataclysmVisualMoment::HopsOut, Hole);
			}
			else if (!bToEach && Device->IsTrap() && FCataclysmMinionBodies::ComesUpRoundItsEnemy(*Device))
			{
				// AND ONE WHOSE STAKES COME UP ROUND WHOEVER SET IT OFF breaks the earth there (Impaler): drawn at its plate, the burst stood up to three metres
				// beside the stakes and the blow, after a Cavalry Charge.
				Off.At = At;
				Off.Toward = At + Device->GetActorForwardVector() * 100.0;
			}
			// ONE THAT STAYS AND CUTS EACH ENEMY ONCE is not torn out of the ground by the first.
			Off.Strength = Params.bTrapStrikesEach ? 0.0f : 1.0f;
			Draw(ECataclysmVisualMoment::AtTheDevice, Off);
		}
		else if (bItsOwnWay && Moment == ECataclysmVisualMoment::Way)
		{
			// ITS LINES GO TO EACH IT STRIKES, as those are drawn.
		}
		else if (bTheDeviceDoesIt && FCataclysmSkillVisuals::IsALine(LooksAs(), Moment))
		{
			// WHAT GOES FROM WHOEVER CASTS TO THE ENEMY goes from the device then (Whisper of Madness: a thread of smoke).
			Place.At = Top;
			Draw(Moment, Place);
		}
		else if (bTheDeviceDoesIt
				 || (Moment == ECataclysmVisualMoment::Way
					 && (ADeviceAlwaysShowsItself(TypeItsEffectsAreDrawnAs()) || !FCataclysmSkillVisuals::HasFor(LooksAs(), Moment))))
		{
			FCataclysmSkillVisuals::PlayForADevice(Avatar(), ECataclysmVisualMoment::DeviceStrikes, Top, Toward, 0.0f, 1.0f, nullptr,
												   TypeItsEffectsAreDrawnAs());
		}
		if (bGreater && (Moment == ECataclysmVisualMoment::Way || Moment == ECataclysmVisualMoment::Hit))
		{
			const bool bAtIt = Moment == ECataclysmVisualMoment::Way;
			FCataclysmSkillVisuals::PlayForADevice(Avatar(), ECataclysmVisualMoment::DeviceFlares, bAtIt ? Top : At, bAtIt ? Toward : At, 0.0f,
												   GreaterShotIsLargerBy, nullptr, TypeItsEffectsAreDrawnAs());
		}
	}

	// AND WHAT IT DOES TO A BODY ITSELF: the user's falls to ash where it leaves, or flares, and a struck one keeps a wound.
	const ACharacter* const Self = Cast<ACharacter>(Avatar());
	if (!Self || !DrawsItsOwnEffects())
	{
		return;
	}
	if (Moment == ECataclysmVisualMoment::Way && !IsAMovementSkill())
	{
		// AND THE FLOOR UNDER A HEAVY BLOW BREAKS, for a skill that leaves no terrain there (Molten Crush). A charge's opens where it ends.
		ACataclysmGroundLook::OpenWhereItStruck(*Avatar(), LooksAs(), At, Toward, TypeItsEffectsAreDrawnAs());
	}
	if (Moment == ECataclysmVisualMoment::Leave && FCataclysmSkillBodies::FallsToAsh(LooksAs()))
	{
		FCataclysmSkillBodies::FallToAsh(*Self, At, TypeItsEffectsAreDrawnAs());
	}
	// NOT FROM A TRAP OR A GADGET: whoever stands elsewhere is not pulled into the floor there.
	else if (Moment == ECataclysmVisualMoment::Leave && !StartsElsewhere() && FCataclysmSkillBodies::SinksAway(LooksAs()))
	{
		FCataclysmSkillBodies::SinkAway(*Self, At);
	}
	else if (Moment == ECataclysmVisualMoment::AsItLands && Body == Self && !bFreeRepeatHasOrigin && FCataclysmSkillBodies::Heats(LooksAs()))
	{
		FCataclysmSkillBodies::Heat(*Self, TypeItsEffectsAreDrawnAs());
	}
	else if (Moment == ECataclysmVisualMoment::Hit && Body && Body != Self)
	{
		AActor& Struck = *const_cast<AActor*>(Body);
		const FVector From = WhereItsBlowComesFrom();
		// WHAT FOLLOWS THE BLOW ON ONE IT PULLS (drops, a tear, what holds it there) OPENS WHEN THE BODY IS THERE: the rules have moved the enemy at
		// once, and its drawn body is still on the way (Snare Line: the cut opened where the enemy had stood, and not at the barbs that make it). AND
		// WHAT A TRAP LEAVES THAT A THROWN BODY SETS OFF, as that body lands (`Later`). The later of the two, and one marking.
		CataclysmSkillTemplateFile::MarkLater(Avatar(), FMath::Max(Later, FCataclysmSkillVisuals::SecondsUntilAPulledBodyIsThere(Struck, From)), Struck,
											  WhatItsBlowLeavesOn(Struck, From, Device != nullptr));
	}
}

FVector UCataclysmSkillTemplate::WhereItsBlowComesFrom() const
{
	const ACataclysmMinion* const Device = CastingDevice();
	const AActor* const Self = Avatar();
	return Device ? Device->GetActorLocation() : StartsElsewhere() || !Self ? CastOrigin() : Self->GetActorLocation();
}

TFunction<void(AActor&)> UCataclysmSkillTemplate::WhatItsBlowLeavesOn(const AActor& Struck, const FVector& StruckFrom, bool bFromADevice, bool bItsWound,
																	 bool bWhatPins) const
{
	const AActor* const Self = Avatar();
	if (!Self)
	{
		return {};
	}
	const FName Row = LooksAs(), Type = TypeItsEffectsAreDrawnAs();
	// THE WOUND OF A SKILL THAT HAS A LOOK FOR ITS CURSE IS THAT CURSE (Anathema's brand), and goes when it does. Any other is the sign of what
	// the blow leaves, and stays for as long as the enemy carries that.
	TArray<FGameplayTag> Kept = FCataclysmSkillVisuals::HasFor(Row, ECataclysmVisualMoment::Cursed) ? NamedEffectTags() : TArray<FGameplayTag>();
	const bool bItsCurse = !Kept.IsEmpty();
	if (!bItsCurse)
	{
		Kept = WhatItsBlowsLeave();
	}
	const float LaidSeconds = LongestAppliedEffectSeconds();
	// NOT ON ONE THE WEAPON IS TORN OUT OF INSTEAD (`LeavesThePinOff`). AN ENEMY THAT CANNOT BE PINNED carries no such tag, so on it the look
	// ends at the first time that is asked, a fifth of a second later.
	const bool bPins = bWhatPins && PinSecondsStatedBy(Params) > 0.0f && !LeavesThePinOff(&Struck) && FCataclysmSkillVisuals::HasFor(Row, ECataclysmVisualMoment::Pinned);
	// THROWN HIGH IT COMES APART over a wide circle, and each enemy gets a part of it: one of the bolas' three balls.
	const float Share = RadiusIsAnAreaWithoutItsTag() ? FCataclysmWarCloseLooks::OneBallsStrength : 1.0f;
	return [By = TWeakObjectPtr<const AActor>(Self), Row, Type, StruckFrom, Kept = MoveTemp(Kept), bItsCurse, LaidSeconds, bItsWound, bPins, Share, bFromADevice,
			bLaterBlow = bRepeatsTheUse](AActor& On)
	{
		if (!By.IsValid())
		{
			return;
		}
		if (bItsWound)
		{
			FCataclysmSkillVisuals::BeginWound(*By, On, Row, Type, StruckFrom, Kept, ECataclysmVisualMoment::Wound, bItsCurse ? LaidSeconds : 0.0f, LaidSeconds, bFromADevice,
											   bLaterBlow);
		}
		if (bPins)
		{
			const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
			FCataclysmSkillVisuals::BeginWound(*By, On, Row, Type, StruckFrom, MakeArrayView(&Pin, 1), ECataclysmVisualMoment::Pinned, 0.0f, 0.0f, bFromADevice, bLaterBlow,
											   Share);
		}
	};
}

void UCataclysmSkillTemplate::ShowWhatPins(AActor& Struck, const FVector& StruckFrom, bool bFromADevice) const
{
	if (const TFunction<void(AActor&)> Shows = WhatItsBlowLeavesOn(Struck, StruckFrom, bFromADevice, /*bItsWound=*/false))
	{
		Shows(Struck);
	}
}

void UCataclysmSkillTemplate::NoteTheNearlyDead(TConstArrayView<AActor*> Struck)
{
	NearlyDeadBefore.Reset();
	for (AActor* const One : Params.KillsBelowPercent > 0.0f ? Struck : TConstArrayView<AActor*>())
	{
		const UAbilitySystemComponent* const Its = IsValid(One) ? UCataclysmTargeting::AbilitySystemOf(One) : nullptr;
		if (Its && Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
				< Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Params.KillsBelowPercent * 0.01f)
		{
			NearlyDeadBefore.Add(One);
		}
	}
}

void UCataclysmSkillTemplate::DrawAsEaten(AActor& Finished) const
{
	const UWorld* const World = GetWorld();
	if (!World)
	{
		return;
	}
	if (EatenAtSeconds != World->GetTimeSeconds())
	{
		EatenAtSeconds = World->GetTimeSeconds();
		EatenThen.Reset();
	}
	if (!EatenThen.Contains(&Finished))
	{
		EatenThen.Add(&Finished);
		DrawItsOwnEffects(ECataclysmVisualMoment::Eaten, Finished.GetActorLocation(), CastOrigin(), &Finished);
	}
}

TArray<FGameplayTag> UCataclysmSkillTemplate::WhatItsBlowsLeave() const
{
	TArray<FGameplayTag> Left = NamedEffectTags();
	if (const FCataclysmAilmentKind* const Kind = Params.Ailment.IsEmpty() ? nullptr : UCataclysmAilments::KindNamedInASkillRow(Params.Ailment))
	{
		Left.AddUnique(UGameplayTagsManager::Get().RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));
	}
	if (Params.bBurns)
	{
		Left.AddUnique(UCataclysmSkillEffects::BurnTag());
	}
	return Left;
}

bool UCataclysmSkillTemplate::PullAndShowIt(AActor* Puller, AActor* Pulled, const FVector& Centre, float DistanceCm,
											const FCataclysmPullRules& Rules) const
{
	const FVector Stood = IsValid(Pulled) ? Pulled->GetActorLocation() : FVector::ZeroVector;
	const bool bPulled = UCataclysmSkillEffects::ApplyPullFrom(Puller, Pulled, Centre, DistanceCm, Rules);
	if (IsValid(Pulled) && FVector::Dist2D(Stood, Pulled->GetActorLocation()) > SeenAsDraggedCm)
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Dragged, Stood, Pulled->GetActorLocation(), Pulled);
	}
	return bPulled;
}

void UCataclysmSkillTemplate::DrawTheWayItWasDragged(const AActor& User, FName LooksAs, FName Type, const FVector& Stood,
													 const AActor& Moved)
{
	FCataclysmVisualPlace Place;
	Place.At = Stood;
	Place.Toward = Moved.GetActorLocation();
	Place.Body = &Moved;
	if (FVector::Dist2D(Place.At, Place.Toward) > SeenAsDraggedCm)
	{
		FCataclysmSkillVisuals::Play(&User, LooksAs, ECataclysmVisualMoment::Dragged, Type, Place);
	}
}

void UCataclysmSkillTemplate::DrawWhatAShotStruck(AActor* Struck, const FVector& CameFrom, bool bFromADevice, int32 Bounces) const
{
	const AActor* const Self = Avatar();
	const UWorld* const World = GetWorld();
	if (!Self || !World || !IsValid(Struck) || !DrawsItsOwnEffects())
	{
		return;
	}
	if (ShotsDrawnAtSeconds != World->GetTimeSeconds())
	{
		ShotsDrawnAtSeconds = World->GetTimeSeconds();
		ShotsDrawnThen = 0;
	}
	if (++ShotsDrawnThen > CataclysmSkillVisualRows::StruckAtOnce)
	{
		return;
	}
	FCataclysmVisualPlace Place;
	Place.At = FCataclysmBodySlide::SeenAt(*Struck);
	Place.Toward = Place.At + (Place.At - CameFrom).GetSafeNormal2D() * 100.0;
	Place.RadiusCm = ScaledRadiusCm();
	Place.Body = Struck;
	Place.bFromADevice = bFromADevice;
	Place.bLaterBlow = bRepeatsTheUse;
	Place.TimesAsLarge = FCataclysmSkillVisuals::BounceTimesAsLarge(Bounces);
	Place.Strength = FCataclysmSkillVisuals::BounceStrength(Bounces);
	Place.StruckFrom = CameFrom;
	FCataclysmSkillVisuals::Play(Self, LooksAs(), ECataclysmVisualMoment::Hit, TypeItsEffectsAreDrawnAs(), Place);
	// ON ONE THE SHOT PULLS, what it leaves opens when the body is there, as a blow's does (`DrawItsOwnEffects`).
	CataclysmSkillTemplateFile::MarkLater(Avatar(), FCataclysmSkillVisuals::SecondsUntilAPulledBodyIsThere(*Struck, CameFrom), *Struck,
										  WhatItsBlowLeavesOn(*Struck, CameFrom, bFromADevice));
}

void UCataclysmSkillTemplate::DrawItsWoundOn(AActor& Struck, const FVector& StruckFrom, bool bFromADevice) const
{
	if (const TFunction<void(AActor&)> Draws = WhatItsBlowLeavesOn(Struck, StruckFrom, bFromADevice, /*bItsWound=*/true, /*bWhatPins=*/false))
	{
		Draws(Struck);
	}
}

void UCataclysmSkillTemplate::DrawWhatARowLaid(TConstArrayView<AActor*> On, const FGameplayTag& Ailment) const
{
	const AActor* const Self = Avatar();
	if (!Self || !Ailment.IsValid() || !DrawsItsOwnEffects())
	{
		return;
	}
	TArray<AActor*> Carry;
	for (AActor* const One : On)
	{
		if (IsValid(One) && UCataclysmSkillEffects::HasTag(One, Ailment))
		{
			Carry.Add(One);
		}
	}
	for (const AActor* const One : CataclysmSkillVisualRows::NearestOf(Carry, Self->GetActorLocation(), CataclysmSkillVisualRows::StruckAtOnce))
	{
		FCataclysmSkillVisuals::BeginWound(*Self, *const_cast<AActor*>(One), LooksAs(), TypeItsEffectsAreDrawnAs(), Self->GetActorLocation(),
										   MakeArrayView(&Ailment, 1));
	}
}

float UCataclysmSkillTemplate::LongestAppliedEffectSeconds() const
{
	float Longest = 0.0f;
	for (const FGameplayTag& One : NamedEffectTags())
	{
		Longest = FMath::Max(Longest, AppliedEffectSeconds(One));
	}
	return Longest;
}

float UCataclysmSkillTemplate::SecondsOfACopyOn(const AActor* Next) const
{
	const UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(Next);
	float Longest = 0.0f;
	for (const FGameplayTag& One : NamedEffectTags())
	{
		Longest = FMath::Max(Longest, UCataclysmSkillEffects::NumbersForEffectTag(One).DurationSeconds);
		if (Its)
		{
			for (const float Left : Its->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(One))))
			{
				Longest = FMath::Max(Longest, FMath::Min(Left, AppliedEffectSeconds(One)));
			}
		}
	}
	return Longest;
}

void UCataclysmSkillTemplate::DrawItsCurseOn(AActor* Cursed, float Seconds) const
{
	const TArray<FGameplayTag> Laid = NamedEffectTags();
	if (const AActor* const Self = Avatar(); Self && IsValid(Cursed) && !Laid.IsEmpty())
	{
		FCataclysmSkillVisuals::BeginWound(*Self, *Cursed, LooksAs(), TypeItsEffectsAreDrawnAs(), Cursed->GetActorLocation(), Laid,
										   ECataclysmVisualMoment::Cursed, Seconds > 0.0f ? Seconds : LongestAppliedEffectSeconds());
	}
}

void UCataclysmSkillTemplate::DrawWhatRose(AActor* Rose, bool bByItself) const
{
	if (IsValid(Rose) && Avatar() && DrawsItsOwnEffects())
	{
		// WHAT IT CLIMBS OUT OF LIES ACROSS ITS WAY, and what burns in it lies along that.
		const bool bOutOfTheFloor = ACataclysmGroundLook::OpenUnderWhatRises(*Avatar(), LooksAs(), *Rose, TypeItsEffectsAreDrawnAs()) != nullptr;
		const FVector At = Rose->GetActorLocation();
		DrawItsOwnEffects(ECataclysmVisualMoment::Rises, At, bOutOfTheFloor ? At + Rose->GetActorRightVector() * 100.0 : At, Rose, bByItself);
		// NOBODY ENDS IT: it goes with the body it is on.
		FCataclysmSkillVisuals::BeginLasting(Rose, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Stands, nullptr, NAME_None,
											 FVector::ZeroVector, ScaledRadiusCm());
	}
}

void UCataclysmSkillTemplate::MakeItsOwnMovement(ECataclysmMovementPart Part, float FitSeconds) const
{
	ACataclysmCharacterBase* const Player = bFreeRepeatHasOrigin ? nullptr : Cast<ACataclysmCharacterBase>(Avatar());
	if (Player && Player->MakesSkillMovements() && FCataclysmSkillMovements::HasOwn(LooksAs()))
	{
		Player->PlaySkillMovement(LooksAs(), Part, FitSeconds);
	}
}

bool UCataclysmSkillTemplate::ItsBodyIsFree() const
{
	const UCataclysmAbilitySystemComponent* const Mine = Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return !CastingDevice() && !(Mine && Mine->AnotherSkillIsInUse(GetCurrentAbilitySpecHandle()));
}

void UCataclysmSkillTemplate::HoldItsMovement()
{
	// ONCE FOR A USE, however often it asks (each rush of a held chain does): it lets go once.
	if (bHoldsAMovement)
	{
		return;
	}
	ACataclysmPlayerCharacter* const Player = bFreeRepeatHasOrigin ? nullptr : Cast<ACataclysmPlayerCharacter>(Avatar());
	bHoldsAMovement = Player && FCataclysmSkillMovements::HasOwn(LooksAs()) && Player->HoldSkillMovement(LooksAs());
}

void UCataclysmSkillTemplate::LetGoOfItsMovement(bool bGivenUp, bool bAlways)
{
	if (!bHoldsAMovement)
	{
		return;
	}
	bHoldsAMovement = false;
	ACataclysmPlayerCharacter* const Holder = Cast<ACataclysmPlayerCharacter>(Avatar());
	const bool bWasSeen = Holder && Holder->LetGoOfSkillMovement(LooksAs());
	if ((bWasSeen || bAlways) && !bGivenUp)
	{
		MakeItsOwnMovement(EndsWithMovement());
	}
}

FName UCataclysmSkillTemplate::TypeItsEffectsAreDrawnAs() const
{
	return UCataclysmCastEffect::DamageTypeFor(Avatar(), ElementTag());
}

FGameplayTag UCataclysmSkillTemplate::ElementTag() const
{
	// ASKED OF THE TAG MANAGER RATHER THAN MATCHED BY STRING, so a tag renamed
	// in the workbook is renamed here too. RequestGameplayTag with
	// ErrorIfNotFound false returns an invalid tag when Element is not a
	// registered parent, which cannot happen while the generated tag list has
	// eight children under it, but costs nothing to allow for.
	static const FGameplayTag Element =
		UGameplayTagsManager::Get().RequestGameplayTag(
			FName(TEXT("Element")), /*ErrorIfNotFound=*/false);
	if (!Element.IsValid())
	{
		return FGameplayTag();
	}

	// The first, not every one. A skill's tags are its Weapon Skills row's
	// `Tags` cell and nothing else, and no row there carries two element tags;
	// every row with a skill name carries exactly one, naming its `DamageType`.
	// A row with no skill name may carry none; it has no shape and is granted
	// as the placeholder ability, which is not a skill template. Held by
	// tools/tests/test_weapon_skill_rows_carry_one_element_tag.py, issue #2005.
	// This comment used to name a C++ test that never existed and to say
	// "exactly one" of every row, which 261 unnamed rows did not hold.
	for (const FGameplayTag& Tag : SkillTags)
	{
		if (Tag.MatchesTag(Element) && Tag != Element)
		{
			return Tag;
		}
	}
	return FGameplayTag();
}

bool UCataclysmSkillTemplate::CommitAndBegin(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	// CommitAbility is what runs ApplyCost and ApplyCooldown. Issue #155 wrote
	// both and nothing called them, because the only ability in the project was
	// the placeholder, which ends immediately and commits nothing.
	//
	// NOT FOR FOLLOW THROUGH'S FREE REPEAT, which is not a use. Issue #1515,
	// ruled 2026-09-24: it pays nothing, starts no cooldown, raises no skill_use,
	// pays no health and spends no next-use charge, so it skips the commit, the
	// two lines after it and the block below, whose `else` gives it the readings
	// of a use nothing measured. It keeps the turn to face its target and the
	// burst at the caster, which are what the player sees of it.
	// EVERY USE BEGINS HITTING WHAT ITS OWN SHAPE HITS. Written here and not below, because a free start skips the
	// block that takes what a row rolled.
	ThisUseHitsAllWithinCm = 0.0f;

	// WHETHER A SKILL GADGET CAST IT, whose end ends a copy that still strikes or throws. See `ItsGadgetIsGone`.
	const ACataclysmMinion* const DeviceCasting = Cast<ACataclysmMinion>(FreeRepeatCastBy.Get());
	bCastByASkillGadget = DeviceCasting && DeviceCasting->IsSkillGadget();

	// AND FROM ITS USER, until its shape chooses otherwise (`ChooseWhereItStarts`). The last use's start is let go here and
	// not as that use ended, because a hit its user took inside its own blow may have cancelled it there
	// (`hit_taken_cancels_skills`), and the rest of that blow, the minion it spares and the ground it leaves still ask where
	// it started. 2026-12-21.
	StartsFrom = FCataclysmUseStart();

	// A NEW USE, NUMBERED AND AIMED, BEFORE ANYTHING READS THE AIM: the skill-use announcement below reads it. The new-code
	// drawbacks' slice 1 (2026-12-18): D1-1 and D3-4. See `BeginANewUse`.
	BeginANewUse();

	// AND WITH NO SECOND ADDED BY A DEATH. Once for each activation and not in `BeginANewUse`, which an aura calls for each pulse.
	SecondsAddedByDeaths = 0.0f;

	// AND EVERY USE BEGINS HAVING SPENT NO FERVOUR, its last use's mark taken off before the commit reads the tags. The
	// Death finish slice A (2026-11-26): the commit below adds what a cost takes (`FervourPaidThisCommit`), Soul Fuel adds
	// its spend, and the mark goes back on after both for a use that spent any.
	FervourPaidThisCommit = 0.0f;
	SoulFuelSpentThisUse = 0.0f;
	SoulBarrageSpentThisUse = 0.0f;
	ReapAgainSpentThisUse = 0.0f;
	FervourSpentByThisUse = 0.0f;
	CollapseSpentThisUse = 0.0f;
	CollapseSpentForBerserking = 0.0f;
	bCollapseIsDue = false;
	MarkTheUseAsSpendingFervour();

	// WHETHER COLLAPSING STAR TAKES THIS USE'S BAR, ASKED BEFORE THE COST IS PAID: "used at full Fervour", and an Ultimate's
	// own 50 would leave no bar full. The Singularity's tree, 2026-12-22.
	const bool bCollapses = WillCollapse();

	// AND A SKILL THAT ROLLS ITS DAMAGE DRAWS THIS USE'S FIGURE, before anything below reads `GetDamagePercent`.
	// Issue #2580, [N3]: "drawn uniformly per use". A free repeat is a use of its own and draws again.
	RolledDamagePercent = Params.RollsItsDamage() ? DrawDamageRoll() : -1.0f;
	MadeTwiceShare = 0.0f;

	if (!bFreeRepeat && !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo,
				   /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return false;
	}

	// A FREE START THAT PAYS, PAYS HERE: THE COST AND NOT THE COOLDOWN. Ruled 2026-10-06. The engine commits the two
	// separately, and this is the cost half alone. See `bFreeRepeatPaysCost`.
	if (bFreeRepeat && bFreeRepeatPaysCost)
	{
		if (!CommitAbilityCost(Handle, ActorInfo, ActivationInfo))
		{
			EndAbility(Handle, ActorInfo, ActivationInfo,
					   /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
			return false;
		}
		// AND WHAT OF THAT COST HEALTH PAYS, which a use pays below and a free start never reaches.
		PayTheCostMovedOntoHealth(GetAbilitySystemComponentFromActorInfo());
	}

	// A USE, RECORDED FOR THE EXPERIENCE A SKILL IN EFFECT EARNS AT A KILL. Issue #3030. Past both commits, so a press
	// the cost or the cooldown refused is not a use; and not for Follow Through's free repeat, which is not a use
	// (issue #1515). The row is `RowThatLevels`, so the basic attack is never recorded.
	if (!bFreeRepeat)
	{
		const UAbilitySystemComponent* Using = GetAbilitySystemComponentFromActorInfo();
		if (ACataclysmPlayerState* User = Using ? Cast<ACataclysmPlayerState>(Using->GetOwnerActor()) : nullptr)
		{
			const UWorld* World = User->GetWorld();
			User->NoteSkillUsed(UCataclysmSkillLevels::RowThatLevels(this), World ? World->GetTimeSeconds() : 0.0);
		}
	}

	// A SKILL TAGGED `Type.Channel` IS A CHANNEL FROM HERE UNTIL IT ENDS. Ruled
	// 2026-10-08. THE ONE PLACE THE STATE IS SET, and `EndAbility` is the one
	// place it is cleared; every designed skill begins here and ends there.
	//
	// PAST BOTH COMMITS, so a press the cost or the cooldown refused has
	// already returned and was never counted: its `EndAbility` above ran with
	// the flag clear and took nothing away.
	//
	// A FREE START IS COUNTED TOO. Follow Through's repeat of a channelled skill
	// and a skill a worn row starts run exactly as a pressed one does, for the
	// skill's whole time, and the ruling is about a skill that is RUNNING and
	// not about one that was paid for. Nothing above this line returned for it.
	//
	// ErrorIfNotFound IS FALSE, as it is for the tags asked for below: a test
	// may run before the tag table is loaded, and an invalid tag matches
	// nothing, so such a skill is simply not a channel.
	//
	// NOT COUNTED TWICE. The flag is clear at every start, because `EndAbility`
	// clears it and the engine does not start an instance that is running; the
	// test guards a count that could never be given back if that ever changed.
	const FGameplayTag ChannelTag = FGameplayTag::RequestGameplayTag(
		TEXT("Type.Channel"), /*ErrorIfNotFound=*/false);
	if (ChannelTag.IsValid() && SkillTags.HasTag(ChannelTag) && !bThisUseCountedAsChannel)
	{
		if (UCataclysmAbilitySystemComponent* Channelling =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			Channelling->NoteChannelBegan();
			bThisUseCountedAsChannel = true;
		}
	}

	// ANNOUNCED ONCE IT HAS BEEN PAID FOR, which is the commit above. Issue #41,
	// slice 4. Every one of the eight skill shapes and the basic attack pass
	// through here, and a skill the cost or the cooldown refused has already
	// returned, so a refused press announces nothing.
	//
	// SWITCHING AN AURA ON IS NO USE, and is announced as none, so that only the sound answers it. See `OnlySwitchesOn`.
	const bool bNoUse = !bFreeRepeat && OnlySwitchesOn();
	if (!bFreeRepeat)
	{
		// AND WHERE IT IS AIMED, read as the skill's own body will read it. `Chaos_Wild_Magic` aims the skill it
		// triggers at the same point. Issue #41.
		const FVector AimedAt = AimPoint();
		UCataclysmCombatEvents::NoteSkillUsed(Avatar(), SkillName, SkillTags, GetDesignedSlot(), &AimedAt,
											  /*bHasCooldown=*/GetBaseCooldown() > 0.0f, /*bOnlySwitchedOn=*/bNoUse);
	}
	if (!bFreeRepeat && !bNoUse)
	{
		// AND A REPEAT THE NOTICE ABOVE MADE A ROW ASK FOR IS PART OF THIS USE, for a skill that makes its own. See
		// `MakesItsRepeatItself`.
		if (UCataclysmAbilitySystemComponent* Asked =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			if (!SkillName.IsEmpty() && Asked->PendingRepeatSkill() == FName(*SkillName) && MakesItsRepeatItself())
			{
				MadeTwiceShare = Asked->PendingRepeatShare();
				Asked->ClearPendingRepeat();
			}
		}

		// AND THE LAST SKILL USED IS THIS ONE, for "You cannot use the same skill twice in a row" (D1-2). A paid use of
		// any slot but the basic attack, which is not a skill use (Q1, ruled 2026-09-14): a basic attack between two
		// uses of one skill neither counts nor clears the record. Written whether or not the row is held, so putting
		// it on mid-fight refuses the skill just used.
		if (GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack)
		{
			if (UCataclysmAbilitySystemComponent* Recording =
					Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
			{
				Recording->NoteSkillUsedLast(Handle);
			}
		}

		PayHealthCost();
	}

	// AND HOW FAR THE CHARACTER HAD MOVED ON FOOT BEFORE THIS USE, READ AND THEN
	// CLEARED. Issue #41, slice 2. Headlong lengthens a melee attack by the metres
	// moved since the one before, which is a question about this use rather than
	// about the instant a blow resolves: a swing lands after its wind-up, by which
	// time the character has walked further.
	//
	// A DIRECT CALL RATHER THAN THROUGH THE SKILL-USED NOTICE ABOVE, because that
	// notice returns at once when nothing is listening, and this has to happen
	// whether anything listens or not.
	//
	// ONLY A MELEE ATTACK THAT IS NO MOVEMENT SKILL CLEARS IT, since 2026-12-22: "since your last one" is said of melee
	// attacks, so a spell between two of them costs none of the run.
	if (UCataclysmAbilitySystemComponent* Cataclysm = bFreeRepeat || bNoUse ? nullptr
			: Cast<UCataclysmAbilitySystemComponent>(
				GetAbilitySystemComponentFromActorInfo()))
	{
		LastMetresMovedBeforeUse = Cataclysm->MetresMovedSinceMeleeAttack();
		Cataclysm->NoteOwnAttack();
		if (IsAMeleeAttackOnFoot())
		{
			Cataclysm->NoteMeleeAttackBegan();
		}

		// AND THE NEXT-USE CHARGES THIS USE SPENDS, here for the reason the
		// tally above is: spent when the use is paid for, ruled 2026-09-24.
		// Issue #1833, phase 2.
		// THE Nth ATTACK OF A WORN "EVERY Nth ATTACK" ROW DEALS NO DAMAGE. Issue
		// #1833, phase 2. An attack is a use that delivers damage itself and is
		// not a spell, the test a "next attack" charge uses; the basic attack
		// is one. Asked before it is counted. A judgement: the Nth attack
		// spends no next-use charge, since it could do nothing with one.
		bThisUseDealsNoDamage = false;
		// AND WHAT A WORN "EVERY Nth ATTACK DEALS MORE" ROW ADDS TO THIS ONE, asked before it is counted: Flurry (the War
		// trees' engine slice E2, 2026-11-27). Applied below, once the next-use charges have set this use's multiplier.
		float NthMorePercent = 0.0f;
		if (DeliversDamageItself() && !UCataclysmSkillEffects::IsSpell(SkillTags))
		{
			bThisUseDealsNoDamage = Cataclysm->NextAttackIsNth();
			Cataclysm->NoteNthEvent(ECataclysmEveryNth::Attack);
			NthMorePercent = Cataclysm->NthAttackMorePercent();
			Cataclysm->NoteNthEvent(ECataclysmEveryNth::AttackMore);
		}
		// AND WHAT A WORN ROW ROLLED FOR THIS USE, a few lines up, when the notice above reached the rows. Ruled
		// 2026-10-06. BOTH ARE TAKEN WHATEVER HAPPENS NEXT, so neither is left for a later use. A use that deals no
		// damage spends no next-use charge and takes no increase, as the Nth attack above does not.
		const bool bRolledNoDamage = Cataclysm->TakePendingUseNoDamage();
		const float RolledIncreasePercent = Cataclysm->TakePendingUseIncreasePercent();
		ThisUseHitsAllWithinCm = Cataclysm->TakePendingUseHitsAllCm();
		const float RolledSelfHitSharePercent = Cataclysm->TakePendingUseSelfHitSharePercent();
		// A USE THAT HITS ITS OWN USER HITS NOBODY ELSE: "instead of the enemy". The owner's decision of 2026-10-06.
		bThisUseDealsNoDamage = bThisUseDealsNoDamage || bRolledNoDamage || RolledSelfHitSharePercent > 0.0f;
		if (bThisUseDealsNoDamage)
		{
			LastNextUseIncreasePercent = 0.0f;
			LastNextUseMoreMultiplier = 0.0f;
		}
		else
		{
			SpendHeldNextUseCharges(Cataclysm);
			if (DeliversDamageItself())
			{
				LastNextUseIncreasePercent += RolledIncreasePercent;
				// FLURRY'S MORE, a multiplier on everything this use deals itself, as an effectiveness charge's is.
				if (NthMorePercent > 0.0f)
				{
					LastNextUseMoreMultiplier *= 1.0f + NthMorePercent / 100.0f;
				}
			}
		}
		// COLLAPSING STAR'S, FIRST OF THE SPENDS A USE MAKES BESIDE ITS COST: "spends it all", so those after it find none. Not
		// for a use a row lets deal no damage, which is no "area skill that deals damage".
		if (bCollapses && !bThisUseDealsNoDamage)
		{
			SpendTheFullBar();
		}
		// SOUL FUEL'S SPEND, AND THE DAMAGE IT BUYS. The Death finish slice A (2026-11-26), issue #2937: "Your skills that
		// have a cooldown, other than movement skills, spend up to 10 Fervour when you use them, and deal +1% increased
		// damage for every 4 points for each Fervour they spend." Spent here, past the commit, so a press the cost or the
		// cooldown refused spends nothing, and a free start never reaches this block. The damage joins the increases
		// this use carries to everything it deals itself (its hits, its projectiles, its ground), as a next-use charge's
		// does (ruled 2026-09-24), for each WHOLE Fervour spent; a use that deals no damage itself (a buff, a summon, a
		// deployable) still spends, and buys nothing with it. A judgement, recorded in docs/DECISIONS.md.
		SoulFuelSpentThisUse = SpendSoulFuel(Cataclysm);
		if (SoulFuelSpentThisUse > 0.0f && !bThisUseDealsNoDamage && DeliversDamageItself())
		{
			LastNextUseIncreasePercent += SoulFuelIncreasePercent(Cataclysm, SoulFuelSpentThisUse);
		}
		// AND SOUL BARRAGE'S SPEND, LAST, so "your current Fervour" is what the cost and Soul Fuel left. The Soul
		// Collector tree's slice 7 (2026-12-20). Past the commit for the reason Soul Fuel's spend is; the projectiles it
		// buys are read where the skill fires (`UCataclysmProjectileSkill::ExtraProjectilesWithRows`).
		// AND REAP AGAIN'S, FOR AN ULTIMATE, BEFORE SOUL BARRAGE'S, so Soul Barrage's half is of what it left. The Soul
		// Collector tree's slice 5 (2026-12-20).
		ReapAgainSpentThisUse = SpendReapAgain(Cataclysm);
		SoulBarrageSpentThisUse = SpendSoulBarrage(Cataclysm);
		// AND THE FREE, EMPOWERED NEXT ABILITY A WORN ROW'S KEPT STACKS BUY AT THEIR CAP: SPENT HERE, BY EVERY PAID USE
		// BUT THE BASIC ATTACK. Ruled 2026-10-17 (O7 c, O8), for the Null Emperor 6-piece: "At 10 stacks, your next
		// ability costs no mana and deals 100% more damage". `ManaCostFor` has already charged this use nothing; past
		// the commit above, so a press the cooldown, a lock or a short pool refused spends nothing. "100% more" is a
		// more on the whole use, the effectiveness charges' multiplier, so 100 doubles it. A use that deals no damage
		// itself, or that a row made deal none, still spends: it was the next ability, and it was free.
		if (GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack)
		{
			const float FreeMore = Cataclysm->SpendFreeNextAbility();
			if (!bThisUseDealsNoDamage && DeliversDamageItself())
			{
				LastNextUseMoreMultiplier *= FreeMore;
			}
		}
		// AND ITS USER TAKES THE SHARE OF WHAT THE USE WOULD HAVE DEALT ONE ENEMY: the use's own priced hit, before
		// any target's defences, as Echo Chamber priced its self hit until issue #2749 (B3) made that a share of the
		// player's maximum health. Dealt as the user's own direct damage to
		// themselves with that rule's delivery, so their own defences reduce it and it neither critically strikes,
		// leeches nor is retaliated against. Here, when the use is paid for, and not when its blow would have landed.
		// A use with no damage of its own deals its user nothing.
		// AND FROM THE WHOLE ATTACK DAMAGE LINE, ruled 2026-10-23 for #2234: the user's own conditioned, scaled and
		// skill-type rows are judged now, with this use's health cost and the metres walked before it, and no row
		// about an enemy reaches it, since no enemy is struck.
		// AND A SPELL'S SPELL DAMAGE IS IN IT, as in its hit on an enemy (#2498).
		if (RolledSelfHitSharePercent > 0.0f && GetDamagePercent() > 0.0f)
		{
			if (AActor* Self = Avatar())
			{
				const float ToAnEnemy = UCataclysmSkillEffects::ModifiedDamage(
					Cataclysm,
					UCataclysmSkillEffects::SkillHitWithNoTarget(Cataclysm, SkillTags, GetDamagePercent(),
						/*SkillHealthCostPercent=*/LastHealthCostPercentOfMaximum,
						/*MetresMovedBeforeBlow=*/LastMetresMovedBeforeUse),
					SkillTags);
				FCataclysmHitDelivery Delivery;
				Delivery.bIsArea = true;
				Delivery.bCannotCriticallyStrike = true;
				Delivery.bCannotLeech = true;
				Delivery.bCannotBeRetaliatedAgainst = true;
				UCataclysmSkillEffects::ApplyDirectDamage(
					Self, Self, ToAnEnemy * RolledSelfHitSharePercent / 100.0f, Delivery);
			}
		}

		// AND THE TWO WINDOWS A SKILL USE OPENS FOR AN ENCHANTMENT. Issue
		// #1826. "After using a charge skill gain 20%-40% increased attack
		// speed for 4 seconds" and "Gain 5%-10% attack speed on basic attack
		// for 4 seconds" are the rows.
		//
		// IN THIS BLOCK BECAUSE THE COMPONENT IS ALREADY IN HAND, and past the
		// commit above, so a press the cost or the cooldown refused opens
		// neither window. That is what "after using" means.
		//
		// A TAG FOR ONE AND THE SLOT FOR THE OTHER, and the difference is not
		// arbitrary. Six weapon skills carry `Keyword.Charge`; the basic attack
		// is not an authored row at all, so it has no designed tag and the slot
		// is the only thing that names it.
		//
		// NOT MUTUALLY EXCLUSIVE, AND NOT WRITTEN AS IF THEY WERE. Nothing stops
		// a future basic attack carrying the charge tag, and if one ever does it
		// should open both windows rather than whichever test came first.
		// ErrorIfNotFound IS FALSE, the refusal `UCataclysmFervour::LeechTag`
		// makes and for its stated reason: a test may run before the tag table
		// is loaded, and an empty tag matches nothing, which is the right
		// answer there. With the default, an automation test would log an
		// error on every skill use.
		//
		// ASKED AFRESH RATHER THAN KEPT IN A STATIC, which is the same choice
		// that precedent makes. A static would be filled by the first call, so
		// one call before the tag table loaded would leave it holding an
		// invalid tag for the life of the process and the window would never
		// open again.
		const FGameplayTag ChargeTag = FGameplayTag::RequestGameplayTag(
			TEXT("Keyword.Charge"), /*ErrorIfNotFound=*/false);

		if (ChargeTag.IsValid() && SkillTags.HasTag(ChargeTag))
		{
			Cataclysm->NoteChargeSkillUsed();
		}

		if (GetDesignedSlot() == ECataclysmAbilitySlot::BasicAttack)
		{
			Cataclysm->NoteBasicAttackUsed();
		}

		// AND A SKILL THAT CREATES A CREATURE. Issue #1815. "Summoning a minion
		// grants you 5%-10% increased damage for 5 seconds" is the row.
		//
		// `Type.Summon` AND NOT `Keyword.Summon`, which is the ruling #1824
		// records. Five weapon skills carry the keyword; only Summon Imp and
		// Subjugate create a creature. Quarry, Compel and Vesselstep command
		// creatures that already exist, and a window opening on those would
		// grant the bonus for summoning nothing.
		const FGameplayTag SummonTag = FGameplayTag::RequestGameplayTag(
			TEXT("Type.Summon"), /*ErrorIfNotFound=*/false);

		if (SummonTag.IsValid() && SkillTags.HasTag(SummonTag))
		{
			Cataclysm->NoteSummonUsed();
		}

		// AND THREE WINDOWS FOR THE MOVEMENT ROWS. Issue #1815, the rows issue
		// #1821 unblocked: "Using your support ability grants you 10%-20%
		// increased movement speed for 3 seconds", "After you use a movement
		// ability you lose 50% movespeed for 3 seconds" and "Casting a spell
		// grants 5%-10% increased movement speed for 3 seconds".
		//
		// THE SLOT FOR TWO AND A TAG FOR THE THIRD, for the reason the charge
		// and basic attack stamps above differ: "your support ability" and "a
		// movement ability" name slots, and "a spell" names a kind of skill.
		//
		// `Type.Spell` IS ON NINE SKILLS TODAY, ALL DEMONIC. Issue #2012. The
		// other six Cataclysms' caster skills are untagged, so this window opens
		// only for those nine until they are tagged.
		if (GetDesignedSlot() == ECataclysmAbilitySlot::Support)
		{
			Cataclysm->NoteSupportSkillUsed();
		}

		if (GetDesignedSlot() == ECataclysmAbilitySlot::Movement)
		{
			Cataclysm->NoteMovementSkillUsed();
		}

		const FGameplayTag SpellTag = FGameplayTag::RequestGameplayTag(
			TEXT("Type.Spell"), /*ErrorIfNotFound=*/false);

		if (SpellTag.IsValid() && SkillTags.HasTag(SpellTag))
		{
			Cataclysm->NoteSpellCast();
			// AND AN "EVERY Nth SPELL" ROW COUNTS IT, after it was paid for.
			// Issue #1833, phase 2.
			Cataclysm->NoteNthEvent(ECataclysmEveryNth::SpellCast);
		}

		// AND MANA WEAVER'S TEN-PIECE BONUS COUNTS A PAID USE OF THE ULTIMATE, after it was paid for, as the Nth
		// spell above is: the cost this use paid was read before this line, so the next use pays twice it. Ruled
		// 2026-10-14. IN THIS BLOCK, so a free start never counts, and past the commit, so a refused use never does.
		// Only while the row is held: a use of the Ultimate without it counts nothing.
		if (UltimateCostDoublesByARow(Cataclysm))
		{
			Cataclysm->NoteUltimateCostDoubled();
		}
	}
	else
	{
		// NOTHING OF THIS PROJECT'S OWN MEASURED ANYTHING, and -1 is the reading
		// the condition refuses on rather than treating as no distance. A
		// Follow Through repeat lands here too: it is not a use, so it has no
		// distance moved before it and no next-use charge spent on it. AND SO
		// DOES AN AURA SWITCHED ON, which is no use either (`OnlySwitchesOn`).
		LastMetresMovedBeforeUse = -1.0f;
		if (bNoUse)
		{
			bThisUseDealsNoDamage = false;
		}
		LastNextUseIncreasePercent = 0.0f;

		// AND THE SHARE A FREE START WAS GIVEN, which is 1 for Follow Through, Wild Magic and Echo Chamber and less
		// for a row that says so. Written into the per-use multiplier because every damage path of a use already
		// reads that one.
		// AND AN ULTIMATE THAT WOULD KEEP ITS USER FROM ATTACKING DEALS ONE HIT'S 400% IN ALL when something else makes it:
		// its user is free to attack meanwhile. The owner, 2026-12-21. See `ShareWhenMadeForItsUser`.
		LastNextUseMoreMultiplier = bFreeRepeat ? FreeRepeatDamageShare * ShareWhenMadeForItsUser() : 1.0f;
		// AND A FREE START THAT PAYS ITS COST SPENDS THE BAR FOR COLLAPSING STAR, as it does for Requiem.
		if (bCollapses)
		{
			SpendTheFullBar();
		}
	}

	// AND WHAT THIS USE SPENT IN ALL, AND ITS MARK. The Death finish slice A (2026-11-26): the cost the commit took and
	// Soul Fuel's spend; Requiem adds its rest when it spends it. "Skills that spend Fervour" are the uses this marks.
	FervourSpentByThisUse =
		FervourPaidThisCommit + CollapseSpentThisUse + SoulFuelSpentThisUse + ReapAgainSpentThisUse + SoulBarrageSpentThisUse;
	MarkTheUseAsSpendingFervour();

	// AND A LATER BLOW OF A USE ALREADY MADE IS DEALT AT THAT USE'S FIGURES (Fault's second blow, 2026-12-21).
	if (bLaterBlowOfAUse)
	{
		TakeTheFiguresOf(FirstBlowsFigures);
	}

	// THE BURST AT THE CASTER, AND THIS IS THE ONLY PLACE IT IS ASKED FOR.
	// Every one of the eight skill shapes calls this function first, so one call
	// here gives all of them the beat that was missing: a skill used to begin
	// with nothing happening at the caster at all. See UCataclysmCastEffect for
	// why that matters and why this fires at the moment of release rather than
	// before it. Issue #811.
	//
	// AFTER THE COMMIT, NOT BEFORE IT. CommitAbility returns false when the cost
	// or the cooldown refuses the skill, and this line is past that return, so a
	// skill that did not fire draws nothing. A flash on a refused skill would
	// read as a bug.
	//
	// ITS RETURN VALUE IS DELIBERATELY DROPPED. Null is the ordinary answer past
	// the effect type's cull distance, outside the view frustum, and in every
	// automation test, which runs with -nullrhi. None of those is a reason not
	// to use the skill.
	//
	// NONE OF IT FOR A USE CAST FROM ANOTHER PLACE. Ruled 2026-10-14: a gadget's copy of its summoner's skill starts
	// from the gadget, and the summoner did not swing, so the summoner is not turned, plays no attack clip and has no
	// burst drawn at its feet. See `bFreeRepeatHasOrigin`.
	AActor* const SwingingAvatar = bFreeRepeatHasOrigin ? nullptr : Avatar();
	// ONE CAST FROM THE PLAYER'S OWN PLACE WITHOUT ITS BODY, Echo Chamber's copy since 2026-12-23, is drawn there all the same.
	if (bFreeRepeatHasOrigin && FreeRepeatCastBy.IsExplicitlyNull() && Avatar() && !DrawsItsOwnEffects()
		&& FVector::Dist2D(FreeRepeatOrigin, Avatar()->GetActorLocation()) < 1.0)
	{
		UCataclysmCastEffect::PlayFor(Avatar(), AimDirection(), TypeItsEffectsAreDrawnAs(), ScaledRadiusCm());
	}
	if (AActor* Self = SwingingAvatar)
	{
		// THE CHARACTER TURNS TO FACE WHAT IT IS HITTING. Decided by the project
		// owner on 2026-09-01, after seeing the first attack animations: a skill
		// aimed its damage and its effect at the cursor while the body kept
		// facing whatever direction it last walked in, so the character swung
		// away from the thing it was killing.
		//
		// EVERY SKILL, NOT JUST THE BASIC ATTACK, because the mismatch is the
		// same for all of them and this function is the one place all eight
		// shapes pass through.
		//
		// YAW ONLY. A character stands upright; pitching it at a cursor on the
		// floor would tip it over.
		//
		// A NO-OP FOR AN ENEMY, WHICH IS WHY IT IS SAFE HERE. AimDirection falls
		// back to the caster's own forward vector when there is no cursor -- and
		// no enemy has one -- so turning to face it changes nothing.
		// ACataclysmHellhoundCharacter uses a skill template and reaches this
		// line every time it casts.
		//
		// AND A PLAYER'S BODY KEEPS FACING THE AIM FOR THE WHOLE SWING when its blow
		// waits for one, walking or not: `WhenTheSwingConnects`, ruled 2026-12-22.
		// Before that a walking player was turned back to the way it walked within
		// a few frames and struck one way while facing another. A skill whose blow
		// waits for nothing turns here and is held no longer.
		FaceTheAim();

		// AND THE WEAPON IS SEEN IN THE HAND AGAIN AS THE NEXT ATTACK OR SKILL BEGINS, whatever of it still flies, which goes on flying (ruled
		// 2026-12-30): the body never swings a hand that is empty. NOT FOR A LATER BLOW OF ONE USE, NOR FOR ONE STARTED IN THE USER'S NAME.
		if (!bFreeRepeat && !bLaterBlowOfAUse)
		{
			FCataclysmEmptyHand::Fill(*Self);
		}

		// A MOVEMENT SKILL GIVES THE TURNING BACK AT ONCE, a free one too: it goes where it goes.
		if (ACataclysmPlayerCharacter* Leaving = IsAMovementSkill() ? Cast<ACataclysmPlayerCharacter>(Self) : nullptr)
		{
			Leaving->StopFacingTheAim();
		}

		// A SKILL WITH EFFECTS OF ITS OWN DRAWS THOSE IN ITS PLACE, each at its moment (2026-12-22).
		if (!DrawsItsOwnEffects())
		{
			UCataclysmCastEffect::PlayFor(Self, AimDirection(), TypeItsEffectsAreDrawnAs(), ScaledRadiusCm());
		}

		// AND THE CHARACTER MOVES. Issue #1126. Until this line the player used
		// every skill it had without moving at all: the effect flashed, damage
		// landed, and the body stood still through it.
		//
		// HERE FOR THE SAME REASON THE CAST EFFECT ABOVE IS. All eight skill
		// shapes call this function first, so this reaches every one of them and
		// the basic attack, and it sits past the commit so a skill refused by
		// its cost or its cooldown animates nothing.
		//
		// WHAT PLAYS IS THE CHARACTER'S BUSINESS, NOT THE SKILL'S. The clip has
		// to suit the skeleton, and the skeletons differ -- see
		// ACataclysmCharacterBase::PlayAttackAnimation. A character with no
		// override does nothing, which is what every enemy does: they animate
		// their own attacks from their own classes with clips from their own
		// packs.
		//
		// SEVEN SHAPES AND NOT EIGHT, WHICH CHANGED ON 2026-09-02. A Movement
		// skill is not a swing and it plays no attack clip. The project owner
		// pressed the Greatsword's charge and reported "he does this weird punch
		// when he starts moving and then switches to running": the three clips
		// the player cycles are the Mannequin's UNARMED attacks, so every skill
		// press threw a punch, and on a charge that punch fought the running the
		// charge had just been given.
		//
		// IT COSTS THE MOVEMENT SHAPE NOTHING ELSE. `SecondsUntilTheSwingConnects`
		// reads a figure `PlayAttackAnimation` leaves behind, and only the
		// Strike, Projectile, Debuff and (2026-12-23) Summon shapes wait on it -- a Movement skill
		// never asks, so skipping the clip cannot move a blow.
		//
		// AND NOT AN AURA TOGGLE, SINCE ISSUE #1180'S RULING. Ruled 2026-09-14
		// under the owner's delegation: "keep the unarmed punch clip for
		// SelfBuff, Summon, Deployable and Aura for now, and suppress it on Aura
		// toggles."
		//
		// A TOGGLE IS AN AURA WITH NO DURATION, which is `UCataclysmAuraSkill`'s
		// own definition: "TOGGLED WHEN IT HAS NO DURATION, TIMED WHEN IT HAS
		// ONE". Conflagration is the toggle; Living Pyre, an Ultimate lasting six
		// seconds, is timed and keeps its punch, which is what leaves the
		// ruling's "and Aura" meaning something. A judgement on the ruling's
		// words, stated in docs/DECISIONS.md; exempting every aura is the other
		// reading and is this line without its second half.
		//
		// SWITCHING ON IS THE ONLY WAY AN AURA REACHES THIS FUNCTION. Switching
		// it off is `UCataclysmAuraSkill::InputPressed` ending it, which never
		// comes here, so this one test is the whole of "on toggles". It costs an
		// aura nothing else, for the reason it cost the Movement shape nothing:
		// an aura never asks `SecondsUntilTheSwingConnects`.
		//
		// THE OTHER THREE NON-STRIKING SHAPES STILL PUNCH, as ruled. A self buff,
		// a summon and a deployable are not swings either, and taking the clip
		// away from them would leave them standing still, which is the state
		// issue #1126 existed to end. There is no gesture in the project for
		// "you did something that is not a swing".
		const bool bAuraToggle =
			Shape() == ECataclysmSkillShape::Aura && Params.Duration <= 0.0f;

		// AND NOT A GADGET PLACED WHILE ANOTHER SKILL IS IN USE (Field Engineer at 4 points, 2026-12-21): its clip would cut
		// short the clip of the use under way, whose blow still lands at its own moment. A judgement.
		const UCataclysmAbilitySystemComponent* const Placing = PlacesAGadget()
			? Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo())
			: nullptr;
		const bool bPlacedDuringAnother = Placing && Placing->AnotherSkillIsInUse(Handle);

		// A MOVEMENT OF ITS OWN COMES FIRST, for every shape, and a skill that has some and none for its start moves nothing
		// here (2026-12-22): see `FCataclysmSkillMovements`.
		ACataclysmCharacterBase* const Moves = Cast<ACataclysmCharacterBase>(Self);
		if (!bPlacedDuringAnother && Moves && Moves->MakesSkillMovements() && FCataclysmSkillMovements::HasOwn(LooksAs()))
		{
			Moves->PlaySkillMovement(
				LooksAs(), BeginsWithMovement(),
				UCataclysmBasicAttack::SecondsBetweenSwingsForTags(
					Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()), SkillTagsForStats()),
				UseTimeOfThisStart());
		}
		else if (Shape() != ECataclysmSkillShape::Movement && !bAuraToggle && !bPlacedDuringAnother)
		{
			// A PLAYER'S CLIP IS FITTED TO THIS SKILL'S RATE, asked with its own tags (attack speed's intervals,
			// 2026-12-14), as `SecondsOfTheWholeSwing` below asks. A creature's is fitted as before.
			if (ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(Self))
			{
				Player->PlayAttackAnimationForSkill(SkillTagsForStats(), UseTimeOfThisStart());
			}
			else if (ACataclysmCharacterBase* Character = Cast<ACataclysmCharacterBase>(Self))
			{
				Character->PlayAttackAnimation();
			}
		}
		// AND THE WEAPON BEGINS TO GLOW as it is raised, for a skill that heats it.
		if (const ACharacter* const Holder = Cast<ACharacter>(Self);
			Holder && !bPlacedDuringAnother && FCataclysmSkillBodies::WeaponHeatOf(LooksAs()) && DrawsItsOwnEffects())
		{
			WeaponGlow = FCataclysmSkillBodies::HeatWeapon(*Holder, LooksAs(), TypeItsEffectsAreDrawnAs(),
											  // A MOVEMENT SKILL PLAYS NO CLIP HERE, and what the character still holds is its last swing's.
											  IsAMovementSkill() ? 0.0f : SecondsItsWeaponHeats());
		}
	}

	// AND THE SKILL-USE SLOW, the owner's ruling of 2026-12-06: 30% less movement speed while a skill is in use. Here,
	// after the swing's clip is chosen, so the swing's time is known. A PRESS OF A MOVEMENT SKILL ends the slow of every
	// use under way and slows nothing itself: the owner's "Pressing a dash/leap ends the slow; the lasting skill keeps
	// running." NOT FOR A FREE START, which is not a press: Follow Through's repeat and a skill a worn row starts.
	if (!bFreeRepeat)
	{
		if (IsAMovementSkill())
		{
			if (UCataclysmAbilitySystemComponent* Moving =
					Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
			{
				Moving->EndTheSkillUseSlow();
			}
		}
		else if (SlowsWhileInUse())
		{
			BeginTheUseSlow();
		}

		// AND ONE ACTIVE SKILL AT A TIME, for the player's presses only: a creature's skills are its own business, and a
		// creature's movement skill must not cancel its own swing. The owner, 2026-12-12. A movement
		// press cuts the swing in use short and cancels a blow still waiting for it; a walked charge and a repeated
		// teleport then keep the others waiting while they run. An aura keeps nobody waiting. Every other press keeps
		// the others waiting for its whole swing, and for its whole run when `ItsWholeRunBlocksOtherSkills`.
		UCataclysmAbilitySystemComponent* User =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
		if (User && Cast<ACataclysmPlayerState>(User->GetOwnerActor()))
		{
			if (IsAMovementSkill())
			{
				User->CancelTheSwingInUse();
				if (ItsWholeRunBlocksOtherSkills())
				{
					User->NoteSkillUseBegan(Handle, 0.0f, /*bWholeRunBlocks=*/true);
				}
			}
			else if (Shape() != ECataclysmSkillShape::Aura)
			{
				// A FLICKER WITH NOBODY LEFT TO STRIKE ENDS AT THIS USE. The owner, 2026-12-21: "you can use your other
				// skills again, and the first one you use ends it." The basic attack comes here too. A movement skill and
				// an aura could be used all along, and end nothing.
				UCataclysmMovementSkill::EndFlickersWithNobodyLeft(User);
				User->NoteSkillUseBegan(Handle, SecondsOfTheWholeSwing(), ItsWholeRunBlocksOtherSkills());
			}
		}
	}

	// AND THE BURNING PATCH OF THE TRAP THAT CASTS THIS USE (Volatile Mixture at 5 points, 2026-12-21).
	LeaveTheTrapsBurningPatch();

	return true;
}

float UCataclysmSkillTemplate::SecondsUntilTheSwingConnects() const
{
	// THE CHARACTER IS THE ONLY THING THAT KNOWS. It chose which of its clips
	// came up in the cycle and what rate to play it at, both inside
	// PlayAttackAnimation, which CommitAndBegin called moments ago.
	//
	// ZERO FOR ANYTHING THAT IS NOT ONE OF OUR CHARACTERS, which is the same
	// answer as "no animation played" and means the blow lands now.
	//
	// AND NOUGHT FOR A USE CAST FROM ANOTHER PLACE, ruled 2026-10-14: `CommitAndBegin` played no clip for it, so the
	// figure the character holds is its last swing's and not this one's. The row's delay below is still added.
	const ACataclysmCharacterBase* Character =
		bFreeRepeatHasOrigin ? nullptr : Cast<ACataclysmCharacterBase>(Avatar());
	const ACataclysmPlayerCharacter* const Copied = bMadeByAFigure ? Cast<ACataclysmPlayerCharacter>(Avatar()) : nullptr;
	// UNLESS A FIGURE OF EMBERS SWINGS THERE: the blow falls when the figure strikes.
	const float WindUp = Character ? Character->SecondsUntilTheSwingConnects()
						 : Copied  ? FCataclysmSkillBodies::GhostStrikesInSeconds(*Copied, LooksAs(), FigureWithinSeconds)
								   : 0.0f;

	// AND THE CAST DELAY A WORN ROW ADDS, AT THIS ONE PLACE. Ruled 2026-10-08,
	// for "Point blank AOE skills have a 0.75-1.5 second cast delay before
	// firing": `blow_delay_seconds`, asked with this skill's own tags so the
	// row's Required Tags decide which skills it reaches.
	//
	// ONLY A SKILL THAT ASKS THIS IS DELAYED, and three shapes are: a strike, a
	// projectile skill and a curse, each through `WhenTheSwingConnects`. A summon
	// asks since 2026-12-23 and is told nought for the row (`SecondsARowDelaysTheBlow`).
	// A movement skill, a self buff, a deployable and an aura never ask, and
	// neither does a strike that is held, so a row cannot delay them.
	//
	// NO BLOW IS IN HAND AND NOTHING MORE IS HANDED OVER. The skill has been
	// paid for and has struck nothing yet.
	//
	// AN AVATAR THAT IS NOT ONE OF OUR CHARACTERS IS STILL ASKED. Its wind-up is
	// nought and the row's seconds are then the whole wait, which is how an
	// automation test's fighter comes to wait at all.
	//
	// NOT FOR A LATER BLOW OF A USE (Fault's second blow, 2026-12-21): the use has fired already, and its row states how
	// long after the first blow the second lands.
	return SwingWaitWithDelay(WindUp, SecondsARowDelaysTheBlow());
}

float UCataclysmSkillTemplate::SecondsARowDelaysTheBlow() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	// NOR FOR A SUMMON, which waits for its body's gesture since 2026-12-23 and which no such row has ever reached.
	return Mine && !bLaterBlowOfAUse && Shape() != ECataclysmSkillShape::Summon
		? Mine->StatForSkill(FName(BlowDelaySecondsStat), SkillTags, 0.0f) * FreeRepeatTimeShare // half, for a repeat
		: 0.0f;
}

const TCHAR* UCataclysmSkillTemplate::BlowDelaySecondsStat = TEXT("blow_delay_seconds");

const TCHAR* UCataclysmSkillTemplate::CastDelayDoesNotHoldStat = TEXT("cast_delay_does_not_hold");

const TCHAR* UCataclysmSkillTemplate::KnockbackTowardAimDegreesStat = TEXT("strike_knockback_toward_aim_degrees");

FVector UCataclysmSkillTemplate::KnockbackTowardAimDirection(const AActor* Self, const AActor* Target) const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const float MostDegrees = Mine
		? FMath::Clamp(Mine->StatForSkill(FName(KnockbackTowardAimDegreesStat), SkillTags, 0.0f), 0.0f, 180.0f)
		: 0.0f;
	if (MostDegrees <= 0.0f || !Self || !Target)
	{
		return FVector::ZeroVector;
	}

	// STRAIGHT AWAY FROM WHERE THE USE IS CAST, and from the target toward the aimed point, both along the floor. An aim
	// on the target itself has no direction, and knocks straight away (ruled 2026-12-14).
	FVector Away = Target->GetActorLocation() - CastOrigin();
	Away.Z = 0.0f;
	FVector ToAim = AimPoint() - Target->GetActorLocation();
	ToAim.Z = 0.0f;
	if (!Away.Normalize() || !ToAim.Normalize())
	{
		return FVector::ZeroVector;
	}

	// TURNED NO FURTHER FROM STRAIGHT AWAY THAN THE STAT'S DEGREES, toward the side the aim is on.
	const float Degrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Away, ToAim), -1.0f, 1.0f)));
	if (Degrees <= MostDegrees)
	{
		return ToAim;
	}
	const float Side = FVector::CrossProduct(Away, ToAim).Z >= 0.0f ? 1.0f : -1.0f;
	return Away.RotateAngleAxis(Side * MostDegrees, FVector::UpVector);
}

bool UCataclysmSkillTemplate::CastDelayHoldsItsCaster() const
{
	if (!Params.bHoldsDuringDelay || Params.CastDelaySeconds <= 0.0f)
	{
		return false;
	}
	// ASKED WITH THE SKILL'S TAGS, so a row scoped to Worldbreaker's frees Worldbreaker alone (WAR-HAM-U-3, 2026-12-14).
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return !(Mine && Mine->StatForSkill(FName(CastDelayDoesNotHoldStat), SkillTags, 0.0f) > 0.0f);
}

bool UCataclysmSkillTemplate::IsAMovementSkill() const
{
	return Shape() == ECataclysmSkillShape::Movement || GetDesignedSlot() == ECataclysmAbilitySlot::Movement;
}

bool UCataclysmSkillTemplate::IsAMeleeAttackOnFoot() const
{
	const FGameplayTag MeleeTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
	return Shape() == ECataclysmSkillShape::Strike && !IsAMovementSkill() && MeleeTag.IsValid()
		&& SkillTags.HasTag(MeleeTag);
}

bool UCataclysmSkillTemplate::NeverWaitsForAnotherSkill() const
{
	// EVERY ULTIMATE WAITS, WHATEVER ITS SHAPE. The owner, 2026-12-21 ("Yes, all four", the page on Ultimates that strike
	// many times, its change 1): until then Everywhere at Once, Danse Macabre and Pale Rider, which are movement skills by
	// their shape, and Living Pyre, an aura, could be started during a Bladestorm and both ran.
	return GetDesignedSlot() != ECataclysmAbilitySlot::Ultimate
		&& (IsAMovementSkill() || Shape() == ECataclysmSkillShape::Aura);
}

float UCataclysmSkillTemplate::PercentOneEnemyTakesInAll() const
{
	// THE ROW'S OWN PARAMETERS AND NOT WHAT WORN ROWS MADE OF THEM, so a row that lengthens the skill still makes a copy
	// of it deal more.
	const FCataclysmSkillShapeParams Row = StampedParamsOf();
	const bool bRepeats = Row.Duration > 0.0f && Row.Interval > 0.0f
		&& (Shape() == ECataclysmSkillShape::Strike || Row.MovementMode == ECataclysmMovementMode::Flicker);
	// ONE AT ONCE AND ONE EACH INTERVAL AFTER, with the hair `UCataclysmStrikeSkill::RepeatsInTheSpin` adds.
	const int32 Strikes = bRepeats ? 1 + FMath::FloorToInt(Row.Duration / Row.Interval + 1.0e-3f) : 1;
	return Strikes * FMath::Max(0.0f, GetDamagePercent()) + FMath::Max(0.0f, Row.FinalHitPercent);
}

float UCataclysmSkillTemplate::ShareWhenMadeForItsUser() const
{
	if (GetDesignedSlot() != ECataclysmAbilitySlot::Ultimate || !ItsWholeRunBlocksOtherSkills())
	{
		return 1.0f;
	}
	// WHIRLWIND OF STEEL LEFT AS A STORM already deals one hit's figure in all by that row's own "less damage", which this
	// use carries too, so it is not lowered twice. Worldbreaker freed by its row (WAR-HAM-U-3) was answered above: a cast
	// that does not hold its caster keeps nobody waiting.
	const UCataclysmStrikeSkill* Spin = Cast<UCataclysmStrikeSkill>(this);
	if (Spin && Spin->SpinIsLeftWhereCast())
	{
		return 1.0f;
	}
	const float OneHit = UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(),
														  ECataclysmAbilitySlot::Ultimate).DamagePercent;
	const float InAll = PercentOneEnemyTakesInAll();
	return OneHit > 0.0f && InAll > OneHit ? OneHit / InAll : 1.0f;
}

bool UCataclysmSkillTemplate::ItsWholeRunBlocksOtherSkills() const
{
	switch (Shape())
	{
	case ECataclysmSkillShape::Strike:
	{
		// A CHANNEL, A HELD CHARGE-UP, OR A SPIN THAT STRIKES ON AN INTERVAL FOR A DURATION.
		const FGameplayTag Channel = FGameplayTag::RequestGameplayTag(TEXT("Type.Channel"), /*ErrorIfNotFound=*/false);
		return (Channel.IsValid() && SkillTags.HasTag(Channel)) || Params.ChargeTime > 0.0f
			|| (Params.Duration > 0.0f && Params.Interval > 0.0f);
	}
	case ECataclysmSkillShape::Projectile:
		// A CAST THE CASTER STANDS STILL FOR (Worldbreaker), unless a row frees the caster (WAR-HAM-U-3, 2026-12-14). A
		// rack of throws is not one.
		return CastDelayHoldsItsCaster();
	case ECataclysmSkillShape::Movement:
	{
		// A WALKED CHARGE AND A REPEATED TELEPORT. Every other movement skill ends in the frame it starts, but a player's
		// leap and charge, which keep the others waiting only until they land (`UCataclysmMovementSkill::BeginTheLeap`). AND A FLICKER
		// THAT CHAINS FROM ENEMY TO ENEMY, which runs for its steps however long its row states (Veilstep's skill
		// enchantment, DTH-DAG-M-6, ruled 2026-12-13). A charge sending a wave ends in the frame it fires, and states a
		// duration, so it is excluded by name (DEM-FST-M-4, ruled 2026-12-13).
		const UCataclysmMovementSkill* Move = Cast<UCataclysmMovementSkill>(this);
		if (Move && Move->SendsAWave())
		{
			return false;
		}
		if (Move && Move->ChainsFromEnemyToEnemy())
		{
			return true;
		}
		// AND A LEAP THAT LEAPS ON FROM ENEMY TO ENEMY, as that chain does (Savage Leap's skill enchantment, WAR-GAX-M-1,
		// 2026-12-19), and a charge that carries on so (Flashpoint's, DEM-SW-M-1, 2026-12-21).
		if (Move && Move->LeapsOnFromEnemyToEnemy())
		{
			return true;
		}
		return Params.Duration > 0.0f
			&& (Params.MovementMode == ECataclysmMovementMode::Charge
				|| Params.MovementMode == ECataclysmMovementMode::Flicker
				|| Params.MovementMode == ECataclysmMovementMode::Inside);
	}
	default:
		return false;
	}
}

bool UCataclysmSkillTemplate::SlowsWhileInUse() const
{
	// MOVEMENT SKILLS ARE EXEMPT, AND AURAS, whichever slot holds them: Living Pyre is an aura on the Ultimate slot.
	// AND A SELF BUFF, A SUMMON AND A DEPLOYABLE, NOT EVEN FOR THEIR SWING, channelled or not: the owner's answer on
	// issue #3197, 2026-12-06, "Yes, none of them slow (Recommended)". Only attacks, curses and projectile skills slow.
	const ECataclysmSkillShape Kind = Shape();
	if (IsAMovementSkill() || Kind == ECataclysmSkillShape::Aura || Kind == ECataclysmSkillShape::SelfBuff
		|| Kind == ECataclysmSkillShape::Summon || Kind == ECataclysmSkillShape::Deployable)
	{
		return false;
	}

	// NOR A SKILL THAT PLACES OR LEAVES A TRAP, whatever its shape (the owner's approval of 2026-12-21: "skills that place or
	// leave traps no longer slow you"). ONE RULE FOR ALL TRAPS: a trap made by an enchantment is placed without a use of
	// its skill, so it never slowed, while Gut Wire, Impaler, Bolt Trap, Proximity Mine, Snare Line and Artillery Barrage did.
	if (Params.bPlacesTrap || Params.LeavesATrap())
	{
		return false;
	}

	const ECataclysmAbilitySlot Designed = GetDesignedSlot();
	return Designed == ECataclysmAbilitySlot::BasicAttack || Designed == ECataclysmAbilitySlot::Heavy
		|| Designed == ECataclysmAbilitySlot::Special || Designed == ECataclysmAbilitySlot::Ultimate;
}

bool UCataclysmSkillTemplate::MakesItsRepeatItself() const
{
	const FCataclysmWeaponSkill Row = RowForItsTrap();
	if (GetDesignedSlot() != ECataclysmAbilitySlot::Ultimate || UCataclysmTriggeredSkill::RepeatsFromARow(Row))
	{
		return false;
	}
	const bool bOnAnInterval = Row.Params.Duration > 0.0f && Row.Params.Interval > 0.0f;
	switch (Row.Shape)
	{
	case ECataclysmSkillShape::Strike:
		return bOnAnInterval || Row.Params.ChargeTime > 0.0f;
	case ECataclysmSkillShape::Projectile:
		return Row.Params.bHoldsDuringDelay && Row.Params.CastDelaySeconds > 0.0f;
	case ECataclysmSkillShape::Aura:
		return bOnAnInterval;
	case ECataclysmSkillShape::Movement:
		return (Row.Params.MovementMode == ECataclysmMovementMode::Flicker && bOnAnInterval)
			|| (Row.Params.MovementMode == ECataclysmMovementMode::Charge && Row.Params.Duration > 0.0f);
	default:
		return false;
	}
}

float UCataclysmSkillTemplate::IntervalWhenMadeTwice(float Stated, float Seconds, bool bOneAtOnce) const
{
	if (MadeTwiceShare <= 0.0f || Stated <= 0.0f || Seconds <= 0.0f)
	{
		return Stated;
	}
	const int32 AtOnce = bOneAtOnce ? 1 : 0;
	const int32 Strikes = AtOnce + FMath::FloorToInt(Seconds / Stated + 1.0e-3f);
	const int32 Later = FMath::RoundToInt(Strikes * (1.0f + MadeTwiceShare)) - AtOnce;
	// A TENTH OF AN INTERVAL SHORT OF THE END, so the last one is not due in the very moment the use ends.
	return Later > 0 ? FMath::Min(Stated, Seconds / (Later + 0.1f)) : Stated;
}

void UCataclysmSkillTemplate::StrikeOnceMoreLater(const FCataclysmWeaponSkill& Again, const FCataclysmUseFigures& Figures,
												  const FVector& Where, const FVector& Aim, float Seconds,
												  const FCataclysmLaterBlow& How) const
{
	AActor* Self = Avatar();
	UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	if (!Self || !Mine || !World || Seconds <= 0.0f)
	{
		return;
	}
	// AND AS WIDE: a use that was itself a free start at a share of its area strikes again at that share.
	const float AreaShare = bFreeRepeat ? FreeRepeatRadiusShare : 1.0f;
	const TWeakObjectPtr<AActor> Striker(Self);

	// HELD BY THE ABILITY SYSTEM AND NOT BY THIS SKILL: the engine clears every timer an ability holds as the ability
	// ends, and this use ends with its swing. AND IT GOES WITH ITS FLOOR: its place is a place of that floor (2026-12-23).
	FCataclysmUntilOver::Ask(*Mine, *World, Seconds, [Striker, Again, Figures, Where, Aim, AreaShare, How, ItsRow = LooksAs(),
												  ItsType = TypeItsEffectsAreDrawnAs()]()
	{
		AActor* const Player = Striker.Get();
		if (!Player || UCataclysmSkillEffects::IsDead(Player))
		{
			return false;
		}
		FVector Lands = Where;
		if (How.bWhereTheUserStands)
		{
			// A TRAP OR A GADGET THAT IS GONE LEAVES IT WHERE THE FIRST BLOW WAS, which is where that stood.
			const AActor* const Device = Figures.CastBy.Get();
			Lands = !Figures.CastBy.IsExplicitlyNull() ? (IsValid(Device) ? Device->GetActorLocation() : Where)
													   : Player->GetActorLocation();
		}
		if (How.DragsWithinCm > 0.0f && How.DragsCm > 0.0f)
		{
			const auto ShowsIt = [Player, &ItsRow, &ItsType](const FVector& Stood, AActor& One)
			{
				DrawTheWayItWasDragged(*Player, ItsRow, ItsType, Stood, One);
			};
			// AND WHERE HEAVIEST BODY TAKES THEM TO THE STRONGEST ENEMY INSTEAD, IT STRIKES THERE, as Crush does.
			const AActor* const Heaviest = UCataclysmEnemyMoves::HeaviestNear(Player, Lands);
			const FVector There = Heaviest ? Heaviest->GetActorLocation() : Lands;
			const TArray<AActor*> Dragged = DragTowardFor(Player, Lands, How.DragsWithinCm, How.DragsCm,
														  /*bBeforeTheStrike=*/true, [](const AActor*) { return false; },
														  /*bOutsideTheHalving=*/false, ShowsIt);
			if (Heaviest && Dragged.ContainsByPredicate([Heaviest](const AActor* Each) { return Each != Heaviest; }))
			{
				Lands = There;
			}
		}
		UCataclysmTriggeredSkill::Trigger(Player, Again, Lands + (Aim - Where), /*DamageShare=*/1.0f, /*bPaysCost=*/false,
										  /*CastFrom=*/&Lands, /*CastBy=*/nullptr, /*RadiusShare=*/AreaShare,
										  /*LaterBlowOf=*/&Figures);
		return false;
	});
}

void UCataclysmSkillTemplate::TheHeldBlowIsOut()
{
	if (!bHoldsItsBlowBack)
	{
		return;
	}
	bHoldsItsBlowBack = false;
	UCataclysmAbilitySystemComponent* const User =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (User && !bFreeRepeatHasOrigin)
	{
		User->StartWhatFollowsTheUse();
	}
}

float UCataclysmSkillTemplate::UseTimeOfThisStart() const
{
	const float Whole = GetUseTime();
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (FreeRepeatTimeShare >= 1.0f || !Mine)
	{
		return Whole;
	}
	const float OneSwing = UCataclysmBasicAttack::SecondsBetweenSwingsForTags(Mine, SkillTagsForStats());
	const float Least = OneSwing > 0.0f ? LeastSecondsOfARepeat / OneSwing : 0.0f;
	return FMath::Min(Whole, FMath::Max(Whole * FreeRepeatTimeShare, Least));
}

float UCataclysmSkillTemplate::SecondsOfTheWholeSwing() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	// ASKED WITH THIS SKILL'S OWN TAGS since 2026-12-14 (attack speed's intervals), so the skill-use slow and one skill
	// at a time follow the rows its clip and its repeats follow.
	// TIMES THIS SKILL'S USE TIME since 2026-12-16, the owner: "No cooldown, slower swing (Recommended)". A Heavy takes
	// 1.2 to 2.2 swings and every other skill one, so attack speed shortens a Heavy's use as it shortens a swing, and the
	// one-skill-at-a-time block, the same-skill block and the use slow last the whole of it.
	const float BetweenSwings =
		Mine ? UCataclysmBasicAttack::SecondsBetweenSwingsForTags(Mine, SkillTagsForStats()) * UseTimeOfThisStart() : 0.0f;
	return FMath::Max(BetweenSwings, SecondsUntilTheSwingConnects());
}

void UCataclysmSkillTemplate::BeginTheUseSlow()
{
	UCataclysmAbilitySystemComponent* Slowed =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Slowed)
	{
		return;
	}

	// A USE OF THIS SKILL STILL SLOWING IS KEPT IN THE COUNT, and its swing's time starts again: the basic attack swung
	// again as its last swing ends. Counted afresh when a movement skill's press released it (its epoch has moved on).
	if (!bThisUseSlows || SlowEpoch != Slowed->SkillUseSlowEpoch())
	{
		SlowEpoch = Slowed->NoteSlowedUseBegan();
	}
	bThisUseSlows = true;
	bSlowActGoing = true;
	bSlowSwingTimeLeft = false;

	UWorld* World = GetWorld();
	const float Swing = SecondsOfTheWholeSwing();
	if (World)
	{
		World->GetTimerManager().ClearTimer(SlowSwingTimer);
		if (Swing > 0.0f)
		{
			// THE GRACE, so the next swing of a held attack is asked for before the slow can lift.
			const float Seconds = Swing + SkillUseSlowGraceSeconds;
			bSlowSwingTimeLeft = true;
			const TWeakObjectPtr<UCataclysmSkillTemplate> Skill(this);
			World->GetTimerManager().SetTimer(SlowSwingTimer, FTimerDelegate::CreateWeakLambda(Slowed, [Skill]()
			{
				if (UCataclysmSkillTemplate* Swung = Skill.Get())
				{
					Swung->SwingTimeOfTheSlowIsUp();
				}
			}), Seconds, /*bLoop=*/false);
		}
	}
}

void UCataclysmSkillTemplate::SwingTimeOfTheSlowIsUp()
{
	bSlowSwingTimeLeft = false;
	ReleaseTheUseSlowIfDone();
}

void UCataclysmSkillTemplate::NoteTheActIsOver()
{
	bSlowActGoing = false;
	ReleaseTheUseSlowIfDone();
}

void UCataclysmSkillTemplate::ReleaseTheUseSlowIfDone()
{
	if (bThisUseSlows && !bSlowSwingTimeLeft && !bSlowActGoing)
	{
		EndTheUseSlow();
	}
}

void UCataclysmSkillTemplate::EndTheUseSlow()
{
	if (!bThisUseSlows)
	{
		return;
	}

	bThisUseSlows = false;
	bSlowSwingTimeLeft = false;
	bSlowActGoing = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SlowSwingTimer);
	}
	if (UCataclysmAbilitySystemComponent* Slowed =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		Slowed->NoteSlowedUseEnded(SlowEpoch);
	}
}

const TCHAR* UCataclysmSkillTemplate::CanShotgunStat = TEXT("can_shotgun");

bool UCataclysmSkillTemplate::CanShotgun() const
{
	// `GetCurrentActorInfo`, which does not ensure on a skill no character holds, as
	// `UCataclysmProjectileSkill::BouncesWithRows` asks. A FLAG, ASKED WITH THE SKILL'S TAGS, so a row requiring
	// `Type.Projectile` reaches every projectile skill, spell or not, and nothing else.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(CanShotgunStat), SkillTags, 0.0f) > 0.0f;
}

TSharedPtr<FCataclysmStruckOnce> UCataclysmSkillTemplate::NewGroupRecord() const
{
	return CanShotgun() ? TSharedPtr<FCataclysmStruckOnce>() : MakeShared<FCataclysmStruckOnce>();
}

float UCataclysmSkillTemplate::SwingWaitWithDelay(float WindUpSeconds, float RowDelaySeconds)
{
	// ADDED, NOT IN PLACE OF. Ruled 2026-10-08: the delay lengthens the wind-up
	// a skill already has.
	//
	// NEVER NEGATIVE. A figure below nought adds nothing; a row that shortened
	// a wind-up would be a different sentence from this one, and a sum below
	// nought would land the blow at the press and take the wind-up with it.
	return WindUpSeconds + FMath::Max(0.0f, RowDelaySeconds);
}

void UCataclysmSkillTemplate::FaceTheAim()
{
	AActor* const Self = Avatar();
	const FVector Aim = Self ? AimDirection() : FVector::ZeroVector;
	if (!Aim.IsNearlyZero())
	{
		FRotator Facing = Aim.Rotation();
		Facing.Pitch = 0.0f;
		Facing.Roll = 0.0f;
		Self->SetActorRotation(Facing);
	}
}

bool UCataclysmSkillTemplate::TurnsItsPlayerToTheBlow() const
{
	// NOT A USE CAST FROM ANOTHER PLACE, which turned nobody when it began, and not a dead player's waiting blow, which
	// still lands (issue #1549) and must not turn the body on the floor.
	return !StartsElsewhere() && Cast<ACataclysmPlayerCharacter>(Avatar())
		&& !UCataclysmSkillEffects::IsDead(Avatar());
}

bool UCataclysmSkillTemplate::IsWaitingForTheSwingToConnect() const
{
	// ACTIVE INCLUDES A TIMER THAT HAS NOT STARTED COUNTING. A timer set in a
	// world whose timer manager has not run since is pending, and
	// `FTimerManager::IsTimerActive` answers true for it, which is what lets a
	// test world that never ticks ask this at all.
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(SwingTimer);
}

void UCataclysmSkillTemplate::WhenTheSwingConnects(TFunction<void()> Blow)
{
	if (!Blow)
	{
		return;
	}

	UWorld* World = GetWorld();
	const float Delay = SecondsUntilTheSwingConnects();

	// STRIKE NOW WHEN THERE IS NOTHING TO WAIT FOR, AND THIS IS AN ORDINARY PATH
	// RATHER THAN AN EXCEPTION. Every enemy reaches it, because enemies animate
	// from their own classes and never set the figure. Every automation test
	// reaches it, because a world built by UWorld::CreateWorld is never ticked
	// and a timer set in one would never fire, so deferring there would silently
	// stop all damage in the suite. A checkout with no animation assets reaches
	// it too.
	//
	// NO WORLD MEANS THE SAME. A timer needs one, and having nowhere to put the
	// blow is not a reason to drop it.
	//
	// A WEARER OF `blow_delay_seconds` IS THE EXCEPTION TO ALL OF THAT, since
	// 2026-10-08: its wait is above nought whatever animated it, so its blow is
	// put on the timer below. A test that gives a fighter that row runs the
	// world's timers itself.
	if (Delay <= 0.0f || !World)
	{
		Blow();
		return;
	}

	// A WEAK LAMBDA, NOT A PLAIN ONE. It binds to this ability object, so a
	// swing still travelling when the ability is destroyed is dropped rather
	// than run against freed memory.
	//
	// AND A CREATURE THAT DIED DURING THE WAIT LANDS NOTHING. Issue #2877: the
	// Corrupted Stalker and the Worn Residue double swing through these templates
	// and wait on this timer, which nothing cleared at a creature's death, so one
	// killed mid-swing still struck. Its blow is dropped and the skill ended as a
	// cancelled one, which clears the timer and strikes nothing, as an interrupted
	// skill does: what a creature's own ordinary swing already does since issue
	// #783 (`ACataclysmEnemyCharacter::HandleDeath` forgets its waiting blow).
	//
	// A CREATURE ONLY. A player's waiting blow is left as it was: the owner
	// answered issue #1549, a dead player's waiting blow, "not important" with no
	// change planned.
	// WHO HOLDS THIS SKILL AND UNDER WHICH HANDLE, remembered now, while the skill is running. Issue #3215.
	// NONE WITH NO ACTOR INFORMATION, and then nothing is asked below, as before.
	const FGameplayAbilityActorInfo* const HeldBy = GetCurrentActorInfo();
	const TWeakObjectPtr<UAbilitySystemComponent> Holder = HeldBy ? HeldBy->AbilitySystemComponent.Get() : nullptr;
	const FGameplayAbilitySpecHandle Held = GetCurrentAbilitySpecHandle();

	// THE PLAYER'S BODY FACES THE AIM FROM THE PRESS UNTIL THE SWING'S TIME IS OVER, ruled 2026-12-22, so a held attack never
	// turns it back between two blows. The swing's time and not the clip's own end: a clip may be shorter than the interval
	// between two swings. With the grace the use slow has, for the same reason: the next swing is asked for before it ends.
	// The aim is asked again at the blow, so the body follows it until then.
	if (TurnsItsPlayerToTheBlow())
	{
		CastChecked<ACataclysmPlayerCharacter>(Avatar())
			->FaceTheAimDuring(this, SecondsOfTheWholeSwing() + SkillUseSlowGraceSeconds);
	}
	// AND THE WEAPON STAYS RAISED FOR AS LONG AS A WORN ROW DELAYS THE BLOW, so that the body strikes when the blow does (2026-12-23).
	if (ACataclysmPlayerCharacter* const Raised = bFreeRepeatHasOrigin ? nullptr : Cast<ACataclysmPlayerCharacter>(Avatar()))
	{
		Raised->HoldTheSwingRaised(SecondsARowDelaysTheBlow());
	}
	World->GetTimerManager().SetTimer(
		SwingTimer,
		FTimerDelegate::CreateWeakLambda(this, [this, Blow, Holder, Held]()
		{
			// A SKILL WHOSE GRANT IS GONE SWINGS NOTHING. Issue #3215. Asked of the ability system and the handle
			// remembered when the swing began, before anything reads the skill's own actor. ONLY THAT CASE: a skill
			// cancelled before its swing connects has this timer cleared by `EndAbility`, and one ended without a cancel
			// lands its blow as before, so this changes nothing else.
			if (!Holder.IsExplicitlyNull() && (!Holder.IsValid() || !Holder->FindAbilitySpecFromHandle(Held)))
			{
				return;
			}
			// THE WAIT IS OVER: a use ended from here on gives up no blow. TAKEN OUT OF THE LAMBDA, because the end of the
			// ability clears this timer and what it holds.
			SwingTimer.Invalidate();
			const TWeakObjectPtr<UCataclysmAbilitySystemComponent> SwingsUser =
				Cast<UCataclysmAbilitySystemComponent>(Holder.Get());
			const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Avatar());
			if (Creature && UCataclysmSkillEffects::IsDead(Creature))
			{
				EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
						   GetCurrentActivationInfo(), true, true);
				return;
			}
			// AT THE AIM IN THE MOMENT OF THE BLOW, so what the blow leaves on the ground along the body's direction (Molten
			// Cleave's slag, Earthquake's star, Upthrust's ridge) lies the way the blow struck.
			if (TurnsItsPlayerToTheBlow())
			{
				FaceTheAim();
				CastChecked<ACataclysmPlayerCharacter>(Avatar())->KeepTheFacingOfTheBlow(this);
			}
			Blow();
			// AND WHAT FOLLOWS THE USE STARTS, now that its blow has landed (2026-12-23).
			if (UCataclysmAbilitySystemComponent* User = SwingsUser.Get())
			{
				User->StartWhatFollowsTheUse();
			}
		}),
		Delay, /*bLoop=*/false);
}

namespace
{
	/** The owner a skill's rows are asked of: the ability system in `ActorInfo`, as the game's own. */
	const UCataclysmAbilitySystemComponent* RowOwnerIn(const FGameplayAbilityActorInfo* ActorInfo)
	{
		return ActorInfo ? Cast<UCataclysmAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;
	}
}

FCataclysmSkillShapeParams UCataclysmSkillTemplate::StampedParamsOf() const
{
	const bool bWrittenSinceTheRebuild = !bParamsRebuilt
		|| !FCataclysmSkillShapeParams::StaticStruct()->CompareScriptStruct(&Params, &LastRebuiltParams, PPF_None);
	return bWrittenSinceTheRebuild ? Params : StampedParams;
}

FCataclysmSkillShapeParams UCataclysmSkillTemplate::CurrentParams(const FGameplayAbilityActorInfo* ActorInfo) const
{
	// A class default has no owner and no use; asking it for its actor information trips an engine ensure.
	const FGameplayAbilityActorInfo* const Asked = ActorInfo ? ActorInfo : (IsInstantiated() ? GetCurrentActorInfo() : nullptr);
	return UCataclysmShapeParamRows::ParamsFor(StampedParamsOf(), Shape(), SkillTags, RowOwnerIn(Asked));
}

void UCataclysmSkillTemplate::PreActivate(const FGameplayAbilitySpecHandle Handle,
										  const FGameplayAbilityActorInfo* ActorInfo,
										  const FGameplayAbilityActivationInfo ActivationInfo,
										  FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
										  const FGameplayEventData* TriggerEventData)
{
	StampedParams = StampedParamsOf();
	Params = UCataclysmShapeParamRows::ParamsFor(StampedParams, Shape(), SkillTags, RowOwnerIn(ActorInfo));
	LastRebuiltParams = Params;
	bParamsRebuilt = true;
	const UWorld* const Playing = GetWorld();
	UseBeganAtSeconds = Playing ? Playing->GetTimeSeconds() : 0.0;
	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
}

void UCataclysmSkillTemplate::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// A WEAPON THAT GLOWED FOR AS LONG AS THE SKILL LASTED COOLS NOW, however it ended. AND ONE HEATED FOR A BLOW THAT IS GIVEN UP.
	// ONLY THE GLOW THIS USE LAID ITSELF: a trap's or a gadget's copy laid none, and another skill's may be on the weapon by now.
	if (const FCataclysmSkillBodies::FWeaponHeat* Heat = WeaponGlow ? FCataclysmSkillBodies::WeaponHeatOf(LooksAs()) : nullptr;
		Heat && (Heat->bForAsLongAsItLasts || (bWasCancelled && IsWaitingForTheSwingToConnect())))
	{
		if (const ACharacter* const Holder = Cast<ACharacter>(Avatar()))
		{
			FCataclysmSkillBodies::CoolWeapon(*Holder, WeaponGlow);
		}
	}
	WeaponGlow = nullptr;
	// AND WHAT SHOWED WHERE ITS BLOW WOULD FALL GOES WITH A BLOW THAT IS GIVEN UP. The blow itself ends it otherwise.
	FCataclysmSkillVisuals::EndLasting(StrikeToCome);
	// AND THE BODY IS LET GO OF. A skill that ran its time out rises from its stance, if that was what the body was doing.
	LetGoOfItsMovement(bWasCancelled);

	// A CANCELLED SKILL STRIKES NOTHING. That is one of the four things issue
	// #1133 requires to still hold once damage moves later in time. Before that
	// issue a refused skill could not deal damage because the refusal and the
	// damage were in the same frame; with a wait in between, an interrupted
	// skill would otherwise still land its blow.
	//
	// ONLY ON CANCELLATION. An ordinary end is called from inside the blow, once
	// it has already landed, so clearing there would be clearing a timer that
	// has already fired.
	//
	// A BLOW GIVEN UP TAKES WHAT WAITS BEHIND IT ALONG, AND THE SWING BREAKS OFF IN THE SAME MOMENT, whatever ended the use: a
	// movement skill's press or a hit (ruled 2026-12-23). A use cast from elsewhere is no swing of the player's body.
	UCataclysmAbilitySystemComponent* const Users = Cast<UCataclysmAbilitySystemComponent>(
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
	// AND A USE ITS PLAYER HELD BACK (`HoldsItsBlowBack`): let go it has struck by now, broken off it never will.
	const bool bASwingWaits = IsWaitingForTheSwingToConnect();
	const bool bABlowWaits = bASwingWaits || bHoldsItsBlowBack;
	bHoldsItsBlowBack = false;
	if (Users && !bFreeRepeatHasOrigin && bABlowWaits)
	{
		if (!bWasCancelled)
		{
			// THE ENGINE CLEARS THE WAIT OF A USE THAT ENDS. What follows it starts on the next tick, outside this end. BUT NOT
			// BEHIND A SKILL THAT WAS TAKEN AWAY, by a change of weapon during its swing: that blow never lands (issue #3215), so
			// what waited behind it is let go. A free repeat's own grant goes with every end of it and says nothing.
			GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Users,
				[Users, Handle, bFree = bFreeRepeat]()
				{
					if (bFree || Users->FindAbilitySpecFromHandle(Handle))
					{
						Users->StartWhatFollowsTheUse();
					}
					else
					{
						Users->DropWhatFollowsTheUse();
					}
				}));
		}
		else
		{
			Users->DropWhatFollowsTheUse();
			if (bASwingWaits && TurnsItsPlayerToTheBlow())
			{
				CastChecked<ACataclysmPlayerCharacter>(Avatar())->BreakOffTheSwing();
			}
		}
	}
	if (bWasCancelled && SwingTimer.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(SwingTimer);
		}
	}

	// WHETHER THIS CALL IS THE ONE THAT ENDS IT. `EndAbility` may be called on an ability that has ended.
	const bool bWasRunning = IsActive();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility,
					  bWasCancelled);

	// A USE WHOSE WHOLE RUN KEPT THE PLAYER'S OTHER SKILLS WAITING STOPS KEEPING THEM, once the ability really has ended.
	if (bWasRunning && !IsActive())
	{
		if (UCataclysmAbilitySystemComponent* User = Cast<UCataclysmAbilitySystemComponent>(
				ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr))
		{
			User->NoteSkillUseEnded(Handle);
		}
	}

	// AND A CHANNEL THAT WAS COUNTED IS GIVEN BACK, HOWEVER THE SKILL ENDED.
	// Ruled 2026-10-08. Its own finish, a cancel from outside and the engine
	// ending it as its ability system is torn down all arrive here, cancelled
	// or not, which is why this does not ask `bWasCancelled` as the event below
	// does.
	//
	// ONLY A USE THAT WAS COUNTED, AND ONLY ONCE. The flag is set in
	// `CommitAndBegin` past the commit and cleared here, so a refused press and
	// a second call on an ended skill both find it clear.
	//
	// AND ONLY ONCE THE ABILITY REALLY HAS ENDED. The engine may put an end off
	// while it holds a scope lock and call this again later; the skill is still
	// running until then, and so is the channel.
	//
	// BEFORE THE `skill_end` EVENT BELOW, so a row acting on that event finds
	// the character no longer channelling: the skill has ended.
	// AND THE ACT OF A USE THAT SLOWS IS OVER, ONCE THE ABILITY REALLY HAS ENDED. The owner's ruling of 2026-12-06. Its
	// swing's time may still be running, as a strike's is after its blow, and the slow then lasts until that has passed.
	// A USE CANCELLED WHILE ITS ACT WAS STILL GOING ends its slow at once: a rack or a channel cut short. A cancel that
	// finds the act over already, as a press its cost refused does on a skill whose last swing is still slowing, leaves
	// that swing's time alone.
	if (bThisUseSlows && !IsActive())
	{
		if (bWasCancelled && bSlowActGoing)
		{
			EndTheUseSlow();
		}
		else
		{
			NoteTheActIsOver();
		}
	}

	if (bThisUseCountedAsChannel && !IsActive())
	{
		bThisUseCountedAsChannel = false;

		// THE ACTOR INFORMATION THE ENGINE HANDED IN, as the event below reads
		// it. With none, or with its ability system already gone, there is no
		// count left to give back to.
		if (UCataclysmAbilitySystemComponent* Channelled = ActorInfo
				? Cast<UCataclysmAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr)
		{
			Channelled->NoteChannelEnded();
		}
	}

	// AND THE SKILL HAS ENDED, WHICH A ROW MAY WAIT ON. Ruled 2026-10-06, for "After using a charge skill you are
	// briefly stunned": `skill_use` is raised when the skill is paid, before a charge has moved, and two charge
	// skills are immune to crowd control while they run.
	//
	// AFTER THE ABILITY HAS ENDED, so that immunity is over when a row acts. NOT FOR A CANCELLED OR INTERRUPTED
	// USE: the sentence says "after using". With the skill's own tags, so a row reaches the kind of skill its
	// Required Tags name.
	if (bWasRunning && !bWasCancelled)
	{
		if (UCataclysmAbilitySystemComponent* Ended = ActorInfo
				? Cast<UCataclysmAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr)
		{
			// The name is written out, as every event is where it is raised; `SkillEndEvent` holds the same.
			Ended->ActOnEvent(FName(TEXT("skill_end")), &SkillTags);
		}
	}

	// A FOLLOW THROUGH REPEAT IS ONE USE, so the flag goes with it. Issue #1515.
	// Cleared here rather than when it began because the aim is read after the
	// wind-up, and the cost and cooldown checks before the activation.
	bFreeRepeat = false;
	bFreeRepeatPaysCost = false;
	FreeRepeatDamageShare = 1.0f;
	FreeRepeatRadiusShare = 1.0f;
	// AND THE PLACE A USE WAS CAST FROM, ruled 2026-10-14. Only a one-use grant ever holds one, and it is removed as
	// it ends; cleared all the same, so nothing that outlives the use can read it.
	bFreeRepeatHasOrigin = false;
	// AND THAT A FIGURE MADE IT, for the same reason.
	bMadeByAFigure = false;
	FigureWithinSeconds = 0.0f;
	FreeRepeatFacing = FVector::ZeroVector;
	FreeRepeatTimeShare = 1.0f;
	// AND THE ACTOR IT WAS CAST FROM, ruled 2026-10-15, for the same reason.
	FreeRepeatCastBy.Reset();
	// AND THAT IT WAS A LATER BLOW OF A USE (2026-12-21), for the same reason.
	bLaterBlowOfAUse = false;
	FirstBlowsFigures = FCataclysmUseFigures();
	bRepeatsTheUse = false;
	// AND THE ENEMY A CLICK SWUNG THIS USE AT, ruled 2026-10-16 (P7-b): it is one use's aim.
	ClickedTarget.Reset();
}

FString UCataclysmSkillTemplate::ReservedFervourByKindText(const AActor* Commander)
{
	int32 Thralls = 0;
	float HeldByThralls = 0.0f;
	float Counted = 0.0f;
	TMap<FString, TPair<int32, float>> Minions;
	Minions.Add(TEXT("Imp"), TPair<int32, float>(0, 0.0f));
	for (const AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Commander))
	{
		const ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(Follower);
		if (!Body)
		{
			continue;
		}
		if (const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Body))
		{
			TPair<int32, float>& Kind =
				Minions.FindOrAdd(Minion->TypeName.IsEmpty() ? FString(TEXT("untyped minion")) : Minion->TypeName);
			++Kind.Key;
			Kind.Value += Minion->ReservedFervourInAll();
		}
		else
		{
			++Thralls;
			HeldByThralls += Body->ReservedFervourInAll();
		}
		Counted += Body->ReservedFervourInAll();
	}
	const float Total = UCataclysmCommand::ReservedFervourOf(Commander);
	FString Text = FString::Printf(TEXT("reserved %.0f: %d thralls %.0f"), Total, Thralls, HeldByThralls);
	Minions.KeySort(TLess<FString>());
	for (const auto& Kind : Minions)
	{
		Text += FString::Printf(TEXT(", %d %s %.0f"), Kind.Value.Key, *Kind.Key, Kind.Value.Value);
	}
	// THE CHOSEN THRALL'S SECOND SHARE, which `ReservedFervourOf` adds and no holder's own field carries.
	if (Total - Counted > 0.5f)
	{
		Text += FString::Printf(TEXT(", the chosen thrall's second share %.0f"), Total - Counted);
	}
	return Text;
}

FString UCataclysmSkillTemplate::FervourFiguresFor(const UAbilitySystemComponent* AbilitySystem,
												   const AActor* Commander, float Cost)
{
	const UCataclysmClassResourceAttributeSet* Resource =
		AbilitySystem ? AbilitySystem->GetSet<UCataclysmClassResourceAttributeSet>() : nullptr;
	if (!Resource)
	{
		return TEXT("no Fervour pool");
	}
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const float Maximum = Cataclysm ? Cataclysm->MaximumClassResource() : Resource->GetMaxClassResource();
	return FString::Printf(TEXT("Fervour %.1f of %.0f (ceiling %.0f of %.0f; %s)"), Resource->GetClassResource(), Cost,
						   Resource->MaximumClassResourceAsked(), Maximum, *ReservedFervourByKindText(Commander));
}

FString UCataclysmSkillTemplate::PressRefusalLine(const UAbilitySystemComponent* AbilitySystem) const
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const AActor* Who = AbilitySystem ? AbilitySystem->GetAvatarActor() : nullptr;
	auto YesNo = [](bool bYes) { return bYes ? TEXT("yes") : TEXT("no"); };

	// THE POOL THE COST IS PAID FROM, by its attribute's name: mana for nearly every character, and whichever pool
	// `CostPool` names for one that pays from another. A cost moved onto health is said so, as `CheckCost` allows it.
	const FGameplayAttribute Pool = CostPool(AbilitySystem);
	const float PoolHeld = AbilitySystem && Pool.IsValid() && AbilitySystem->HasAttributeSetForAttribute(Pool)
		? AbilitySystem->GetNumericAttribute(Pool) : 0.0f;
	const FString CostPart = ManaCostPaidAsHealthPercent(AbilitySystem) > 0.0f
		? FString(TEXT("its cost paid in health"))
		: FString::Printf(TEXT("%s %.1f of %.0f"), *Pool.GetName(), PoolHeld, ManaCostFor(AbilitySystem));

	// THE CHARGES, WHICH IS WHAT `CheckCooldown` COUNTS: none held is a cooldown running. AND THE DELAY BEFORE THE NEXT
	// USE OF A SKILL WITH CHARGES, which `ProcessAbilityInput` asks before it tries the skill (the owner, 2026-12-12).
	const FString ChargesPart = GetBaseCooldown() <= 0.0f ? FString(TEXT("no cooldown"))
		: Cataclysm ? FString::Printf(TEXT("charges %d; next use in %.2f s"),
									  Cataclysm->SkillChargesHeld(Slot, SkillTagsForStats()),
									  Cataclysm->SkillChargeDelaySecondsLeft(Slot))
					: FString(TEXT("charges unread"));

	const bool bLocked = Cataclysm && GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack
		&& (Cataclysm->StatForSkill(FName(UCataclysmSkillSlots::LockedStat), SkillTags, 0.0f) > 0.0f
			|| FCataclysmVoidModifiers::OnlyTheBasicAttackFor(Who));

	// AND, FOR A TRAP SKILL, WHETHER ITS TRAP CAN BE PLACED, which `CanActivateAbility` asks since the Saboteur
	// rework's slice (a) (2026-12-02): its reserve against the pool's room.
	// AND "THE SAME SKILL TWICE IN A ROW" (D1-2), said only when it refuses, so every line written before it existed reads
	// as it did.
	const FString RepeatPart = RefusedAsTheSameSkillTwice(AbilitySystem, GetCurrentAbilitySpecHandle())
		? FString(TEXT("; refused as the same skill twice in a row")) : FString();

	const FString TrapPart = Params.bPlacesTrap
		? FString::Printf(TEXT("; trap reserving %.0f can be placed %s"),
						  ACataclysmMinion::SkillTrapReserveFor(Who, RowForItsTrap().Slot),
						  YesNo(ACataclysmMinion::RowTrapCanBePlaced(Who, RowForItsTrap().Slot)))
		: FString();

	return FString::Printf(TEXT("%s in %s: %s; %s; %s; locked %s; cannot act %s; feared %s; weapon planted %s%s%s"),
						   *SkillName, *CataclysmAbilitySlots::Tag(Slot).ToString(),
						   *FervourFiguresFor(AbilitySystem, Who, FervourCostFor(AbilitySystem)), *CostPart,
						   *ChargesPart, YesNo(bLocked), YesNo(Who && UCataclysmSkillEffects::CannotAct(Who)),
						   YesNo(Who && UCataclysmFear::IsFeared(Who)),
						   YesNo(Who && ACataclysmPlantedWeapon::HeldBy(Who) != nullptr), *TrapPart, *RepeatPart);
}

void FCataclysmWhatRuns::EndsIt(const TCHAR* const Name, const FTimerHandle& Timer)
{
	if (World.GetTimerManager().IsTimerActive(Timer))
	{
		EndingIt.Add(Name);
	}
}

void FCataclysmWhatRuns::EndsIt(const TCHAR* const Name, const bool bSo)
{
	if (bSo)
	{
		EndingIt.Add(Name);
	}
}

void FCataclysmWhatRuns::AlsoRuns(const TCHAR* const Name, const FTimerHandle& Timer)
{
	if (World.GetTimerManager().IsTimerActive(Timer))
	{
		Beside.Add(Name);
	}
}

void UCataclysmSkillTemplate::TellWhatRuns(FCataclysmWhatRuns& Runs) const
{
	Runs.EndsIt(TEXT("the swing"), SwingTimer);
}

float UCataclysmSkillTemplate::SecondsOfThisUse() const
{
	const UWorld* const World = GetWorld();
	return World && IsActive() ? static_cast<float>(World->GetTimeSeconds() - UseBeganAtSeconds) : 0.0f;
}

bool UCataclysmSkillTemplate::NothingWillEndThisUse() const
{
	const UWorld* const World = GetWorld();
	if (!World || SecondsOfThisUse() <= 1.0f)
	{
		return false;
	}
	FCataclysmWhatRuns Runs(*World);
	TellWhatRuns(Runs);
	return Runs.EndingIt.IsEmpty();
}

FString UCataclysmSkillTemplate::PressUnansweredLine() const
{
	const UWorld* const World = GetWorld();
	if (!World)
	{
		return SkillName;
	}
	FCataclysmWhatRuns Runs(*World);
	TellWhatRuns(Runs);
	return FString::Printf(TEXT("%s in %s has run %.1f s and nothing is left that will end it (beside it: %s; shots in the air: %d)"),
						   *SkillName, *CataclysmAbilitySlots::Tag(Slot).ToString(), SecondsOfThisUse(),
						   Runs.Beside.IsEmpty() ? TEXT("none") : *FString::Join(Runs.Beside, TEXT(", ")), Runs.ShotsInTheAir);
}

bool UCataclysmSkillTemplate::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	// A LATER BLOW OF A USE ALREADY MADE IS REFUSED BY NONE OF WHAT FOLLOWS (Fault's second blow, 2026-12-21): each is
	// about whether the character may act now, and the character acted when the first blow fell. See `bLaterBlowOfAUse`.
	if (bLaterBlowOfAUse)
	{
		return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
	}

	// A LOCKED SKILL REFUSES BEFORE ANYTHING ELSE IS ASKED. Issue #41, slice 3a.
	// `UCataclysmSkillSlots::LockedStat` carries the whole argument for being a
	// stat rather than a tag; this is where it is read.
	//
	// BEFORE `Super::` AND NOT AFTER, for two reasons. It is the cheapest
	// refusal, and it is the more specific one: a player whose skill is locked
	// should not be told it is on cooldown, which is what letting the engine's
	// checks run first would put in `OptionalRelevantTags`.
	//
	// NOTHING IS SPENT EITHER WAY. Cost and cooldown are only CHECKED here;
	// `CommitAbility`, reached from `CommitAndBegin`, is what spends them. So
	// this is not the "refused before it costs anything" claim -- every refusal
	// in this function has that property. It is about which reason wins.
	//
	// ASKED WITH THIS SKILL'S OWN TAGS, which is what makes one stat serve both
	// a lock on a single slot and a lock on everything.
	// `UCataclysmAbilitySystemComponent::StatForSkill` passes them into the stat
	// pipeline, which scopes each modifier by them, and every designed skill
	// carries a `Slot.<Name>` tag -- measured, 403 of the 403 rows in
	// `game/Data/WeaponSkills.csv`, across six slot names. So an enchantment row
	// scoped to `Slot.Ultimate` reaches only Ultimates with no code here knowing
	// about slots at all.
	//
	// THE BASIC ATTACK IS EXEMPTED BY NAME, AND A COMMENT HERE ONCE CLAIMED IT
	// DID NOT NEED TO BE. That claim was wrong and it is worth saying why, so
	// nobody removes this. `UCataclysmBasicAttack` is a function library, which
	// is true and is NOT the same as the basic attack being no ability: its
	// `Swing` finds a granted ability by slot tag and calls
	// `TryActivateAbility`, and that ability is a `UCataclysmSkillTemplate`
	// whose `Slot` is `BasicAttack`. So it arrives here like everything else,
	// and an UNSCOPED lock would take it away.
	//
	// WHICH THE DESIGN FORBIDS. Edict of Silence, the dungeon modifier slice 3b
	// builds, says "Only basic attacks function during this period" -- so the one
	// thing that must keep working is the one an unscoped lock would stop. A
	// player with every slot refused and no basic attack cannot act at all.
	//
	// AND THIS FILE ALREADY DOES IT TWICE, which is what settles it as the house
	// pattern rather than a special case invented here: the planted-weapon
	// refusal exempts the Basic slot with the reason in terms -- "refusing every
	// slot would leave them unable to act at all ... which reads as the game
	// having stopped working rather than as a cost" -- and the health-cost path
	// returns early on it.
	//
	// NO `skill_locked` ROW CARRIES `Slot.Basic`, WHICH IS WHY THE EXEMPTION
	// ABOVE COSTS NOTHING RATHER THAN HIDING ANYTHING. This said "Slice 3a's only
	// source is scoped to `Slot.Ultimate` and no row carries `Slot.Basic`, so
	// nothing reaches this yet ... It is here for slice 3b", and the second half
	// stopped being true. Then it said no row at all carries `Slot.Basic`, which
	// stopped being true when the two rows converting the basic attack into a
	// deployable and into a placeable were scoped to it; neither is a lock. The
	// only enchantment that would lock the basic attack, "Can't use a basic
	// attack", was retired by the owner at weight 0 on 2026-10-08 (issue #1651).
	//
	// A FALLBACK OF ZERO MEANS AN UNKNOWN CHARACTER IS NOT LOCKED. A creature's
	// ability system is never given a character stat line and a player's has
	// none before its first refresh; refusing those would take every skill away
	// from them.
	//
	// WHAT TURNS THIS ON. This said "NOTHING TURNS THIS ON YET, AND THAT
	// IS DELIBERATE RATHER THAN UNFINISHED ... Issue #1628 carries that row, the
	// `RequiredTags=Slot.Ultimate` scoping it needs", which was true when it was
	// written, was already false when issue #1764 recorded it, and is false
	// today. #1628 is closed. What exists on this branch:
	//
	//   game/Data/EnchantmentEffects.csv   `Slot.Movement`, under the condition
	//                                      `stationary_for_seconds` 2.0
	//   game/Data/EnchantmentEffects.csv   `Slot.Ultimate`, under the condition
	//                                      `health_at_or_above` 50.0
	//   the dungeon modifier               `Celestial_Edict_of_Silence`, UNSCOPED,
	//                                      for 15 seconds every 90
	//   the dungeon modifier               `Void_Anti_Magic_Zones`, scoped to
	//                                      `Type.Spell`, while the player stands
	//                                      in one of its zones
	//
	// THE EDICT IS THE ONE THAT MAKES THIS BRANCH MATTER, AND IT IS UNLIKE THE
	// OTHERS. The enchantments lock ONE slot under a condition the player
	// controls, and Anti-Magic Zones locks spells only; the Edict locks EVERY slot
	// but this one, on a clock, with nothing the player can do about it. That is
	// why the exemption above is unconditional rather than a courtesy: the row's
	// own words are "Only basic attacks function during this period".
	//
	// THE PLAYER IS TOLD WHEN A SKILL REFUSES HERE, SINCE ISSUE #1810 (BUILT IN
	// #1819). `UCataclysmSkillBar` asks this same stat with each slot's own skill
	// tags and marks the slot locked, and the heads-up display names a lock on
	// every skill. This comment said the player was told nothing; that stopped
	// being true when #1819 merged, and it was corrected while building
	// `Void_Anti_Magic_Zones`. The refusal still returns before `Super::`, so the
	// engine's own checks never give the player a different reason.
	if (GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack)
	{
		if (const UCataclysmAbilitySystemComponent* Cataclysm =
				Cast<const UCataclysmAbilitySystemComponent>(
					ActorInfo ? ActorInfo->AbilitySystemComponent.Get()
							  : nullptr))
		{
			if (Cataclysm->StatForSkill(FName(UCataclysmSkillSlots::LockedStat),
										SkillTags, 0.0f) > 0.0f)
			{
				return false;
			}
			// AND THE VOID'S ENEMY MODIFIERS, which leave only the basic attack: a Nullification Field, corrupted ground,
			// or madness with no minion to turn on the player. 2026-12-22. The skill bar asks the same function.
			if (FCataclysmVoidModifiers::OnlyTheBasicAttackFor(Cataclysm->GetAvatarActor()))
			{
				return false;
			}
		}
	}

	// "YOU CANNOT USE THE SAME SKILL TWICE IN A ROW" (D1-2, the new-code drawbacks' slice 1, 2026-12-18), beside the lock
	// and for its reason: a refusal the player is shown on the bar. NOT FOR A FREE REPEAT, which is no use of the
	// player's (it raises no skill use and records none), so a row that repeats a skill still repeats it. `bFreeRepeat`
	// and not `FreeRepeatCastBy`, which only a cast in the player's name sets: Follow Through's repeat sets neither
	// caster nor a new instance, only this flag.
	if (!bFreeRepeat
		&& RefusedAsTheSameSkillTwice(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr, Handle))
	{
		return false;
	}

	// A STUNNED, KNOCKED-DOWN OR FEARED CHARACTER USES NO SKILL, BY ANY ROUTE. Issue #1627, ruled 2026-10-27 by the
	// coordinating session: Stun and Knockdown "cannot act at all", Fear "cannot attack or use a skill". The key press
	// asked this (`ACataclysmPlayerController::IsPawnStunned`); a repeat, a kept-stack cast, a held trigger and a dungeon
	// rule's copy did not. Beside the lock, for the lock's reason. THE BASIC ATTACK IS INCLUDED: every caller of
	// `UCataclysmBasicAttack::Swing` asks `MaySwing`, the same question, first. NOT A CAST NAMING ITS CASTER (Q1): a
	// gadget, trap or Tyrant's Minion casting in the player's name asks its own `CannotAct`; read as Withered Touch reads it.
	// NOR AN ULTIMATE A LETHAL HIT USES (Nothing Stops It, 2026-12-22): its sentence has no exception for a stunned
	// character, and a hit that kills often stuns. The two questions further down about a swing drawn back and a sunk
	// character are not asked of it either, because the skill they are about is ended before it is used.
	const UCataclysmAbilitySystemComponent* Hit = Cast<const UCataclysmAbilitySystemComponent>(
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
	const bool bForALethalHit =
		Hit && Hit->IsUltimateForALethalHit() && GetDesignedSlot() == ECataclysmAbilitySlot::Ultimate;
	const AActor* HardStopped = ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar();
	if (!bForALethalHit && FreeRepeatCastBy.IsExplicitlyNull()
		&& (UCataclysmSkillEffects::CannotAct(HardStopped) || UCataclysmFear::IsFeared(HardStopped)))
	{
		return false;
	}

	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags,
								   OptionalRelevantTags))
	{
		return false;
	}

	// A CHARACTER STANDING IN AN ENEMY'S PIT CANNOT LEAP OUT OF IT. The Warhammer's
	// Crater: "anything inside has to climb out: enemies in the pit cannot charge
	// or leap." An enemy's charge is refused in
	// `ACataclysmEnemyCharacter::BeginCharge`, which is C++ on the creature
	// rather than a skill template; this is the other half, and it covers the
	// player as well as any creature that ever gets a Movement skill. NOT IN ONE
	// THE CHARACTER OR ITS SIDE OPENED (2026-12-23): the sentence says "enemies".
	//
	// HERE RATHER THAN IN `ActivateAbility`, so a refused leap costs no mana and
	// starts no cooldown. By the time `ActivateAbility` runs, `CommitAndBegin`
	// has already spent both.
	//
	// EVERY MOVEMENT MODE, NOT ONLY `Leap`. The row says a creature cannot leave
	// by leaping, and a blink, a charge and a flicker all leave the same way. A
	// pit that stopped one arc and let a blink through would be a hole with a
	// door in it.
	if (Shape() == ECataclysmSkillShape::Movement
		&& ACataclysmTerrain::IsHeldInAPit(ActorInfo ? ActorInfo->AvatarActor.Get()
													 : Avatar()))
	{
		return false;
	}

	// A CHARACTER WHOSE WEAPON IS IN THE GROUND FIGHTS UNARMED. The Greatsword's
	// Buried Fire: "you fight unarmed until you do." Its row states
	// `DisarmsUntilRecalled=1` and nothing read it until 2026-09-02.
	//
	// A REFUSAL RATHER THAN A REMOVAL, AND THAT IS THE WHOLE OF WHY THIS IS HERE
	// AND NOT IN `UCataclysmWeaponSlotsComponent`. That component's
	// `UnequipWeapon` begins with `GrantedHandles.TakeFromAbilitySystem`, which
	// revokes every ability the weapon granted -- including the running Buried
	// Fire that is holding the sword. Taking the weapon away for real would
	// destroy the state the second press needs. Nothing is taken away here, so
	// there is nothing to give back and no way to be left permanently weaponless.
	//
	// THE SKILL THAT PLANTED IT IS EXEMPT, WHICH IS WHAT MAKES IT RECOVERABLE,
	// and `bDisarmsUntilRecalled` is how it names itself. Buried Fire is the only
	// row in the sheet that states it.
	//
	// SO IS THE BASIC ATTACK, DELIBERATELY. "You fight unarmed" says the
	// character goes on fighting; refusing every slot would leave them unable to
	// act at all for ten seconds, which reads as the game having stopped working
	// rather than as a cost. WHAT THEY SWING FOR IS THE UNARMED BASE, since
	// 2026-10-05 and issue #1166: `ACataclysmPlantedWeapon::LeavesUnarmed` has
	// the equipment component leave the planted weapon's lines out. Until then
	// the swing still used the buried weapon's damage, because the item is still
	// worn.
	//
	// THE EXEMPTION IS A STRIKE'S ALONE, since 2026-11-28 (issue #2972). A thrown weapon that embeds (the War
	// Greatsword's Sundering Throw, a Projectile stating the same flag) has ended by the time it is in the ground and
	// comes back by itself, so a second throw while it stands would be a throw of a weapon the character is not
	// holding. Refused like every other skill of the weapon.
	if (GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack
		&& !(Params.bDisarmsUntilRecalled && Shape() == ECataclysmSkillShape::Strike)
		&& ACataclysmPlantedWeapon::HeldBy(
			   ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar()))
	{
		return false;
	}

	// A CHARACTER WITH A SWING DRAWN BACK MAY BE UNABLE TO ACT AT ALL. The
	// Greatsword's The Whole Weight: "you cannot move, act or be healed",
	// written as `HoldForbids=Acting, Healing`. Issue #1162.
	//
	// THE BASIC ATTACK IS REFUSED TOO, WHICH IS THE OPPOSITE OF THE PLANT ABOVE
	// AND IS THE ROW'S OWN WORDING. "You fight unarmed" says the character goes
	// on fighting, so Buried Fire leaves the basic attack alone; "you cannot
	// act" says it does not. The player's basic attack fires on its own timer,
	// so without this a held Ultimate would be swinging a greatsword while it
	// was held over the character's head.
	//
	// THE HELD SWING'S OWN RELEASE IS UNTOUCHED, because it is not an
	// activation: `UCataclysmStrikeSkill::InputReleased` and the hold timer both
	// act on an ability that is already running and never come through here.
	//
	// ONLY WHEN THE ROW SAYS SO. Backswing is held the same way and states
	// nothing here, because its own text says only "you cannot move while
	// holding".
	if (!bForALethalHit && UCataclysmStrikeSkill::AHeldSwingForbids(
			ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar(),
			TEXT("Acting")))
	{
		return false;
	}

	// A SUNK CHARACTER USES NO OTHER SKILL, ITS BASIC ATTACK INCLUDED (Q16 of Barrow Leap's held sink, DTH-GS-M-4,
	// 2026-12-13). Its own leap is running, so the engine never asks it to activate again here; its burst is a release.
	// AND ONE INSIDE AN ENEMY THE SAME WAY (Under Its Skin, 2026-12-22), which `IsSinking` answers for as well.
	if (!bForALethalHit && UCataclysmMovementSkill::IsSinking(ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar()))
	{
		return false;
	}

	// A STRIKE WHOSE THROWN WEAPON IS STILL IN THE WOUND IS REFUSED, IT ALONE, until the weapon is back. Gravepoint's
	// skill enchantment (DTH-DAG-H-6, ruled 2026-12-12, option (b)): "the dagger stays in the wound and Gravepoint cannot
	// be used again until it returns 4 seconds later". Not the planted weapon's disarm above, which refuses every skill
	// of the weapon; the sentence names Gravepoint. A FREE REPEAT IS NOT REFUSED: it is the same use's second strike
	// ("strikes twice", DTH-DAG-H-7) or another source's copy, and it lodges nothing (`ThrowTheBlow`).
	if (const UCataclysmStrikeSkill* Strike = Cast<UCataclysmStrikeSkill>(this))
	{
		if (!bFreeRepeat && Strike->LodgedSecondsLeft() > 0.0f)
		{
			return false;
		}
	}

	// A TRADE NEEDS SOMETHING TO TRADE PLACES WITH. The Staff's Vesselstep:
	// "trade places with a creature you command up to 14 meters away."
	//
	// REFUSED HERE FOR THE REASON THE PIT ABOVE IS. With nothing to swap with
	// there is no destination at all: every other movement mode falls back to the
	// aimed point, and this one cannot, because the row says the destination IS
	// the creature. Letting it through would either spend the mana and the
	// cooldown on a skill that then stood still, or turn Vesselstep into a blink,
	// which is a different skill.
	//
	// AND ONLY A CREATURE THE CHARACTER CAN SEE, ruled by the coordinating session on 2026-11-20 (issue #2792): a
	// trade is an exchange of places, and with a creature behind a wall it would carry the character through the
	// wall. `ThingsCommandedInSightOf` says what blocks the sight. With nothing in sight, the press is refused here,
	// before anything is spent.
	//
	// THE MODE THE PLAYER'S ROWS LEAVE IT, asked now (issue #3098): a row may turn a stamped Swap into another mode,
	// and this is decided before the use that would rebuild `Params`. No row sets Swap, so only a stamped one is asked.
	if (StampedParamsOf().MovementMode == ECataclysmMovementMode::Swap && !StampedParamsOf().bSwapsWithEnemy
		&& CurrentParams(ActorInfo).MovementMode == ECataclysmMovementMode::Swap
		&& UCataclysmCommand::ThingsCommandedInSightOf(
			   ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar(),
			   ScaledRangeCm()).IsEmpty())
	{
		return false;
	}

	// AND A MOVE THAT GOES TO AN ENEMY NEEDS ONE IT CAN GO TO, refused here for the same reason: the Void Dagger's
	// Trade Places and Under Its Skin (2026-12-22).
	if (const UCataclysmMovementSkill* Move = Cast<UCataclysmMovementSkill>(this);
		Move && Move->HasNoEnemyToGoTo(ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar(), CurrentParams(ActorInfo)))
	{
		return false;
	}

	// A TRAP SKILL WHOSE TRAP CANNOT BE PLACED IS REFUSED HERE, BEFORE ANYTHING IS SPENT. The Saboteur rework's slice
	// (a), approved 2026-12-02: a trap skill's trap reserves Fervour (`ACataclysmMinion::PlaceRowTrap`), and the press
	// is paid in `CommitAndBegin` before the trap is placed, so a pool with no room would otherwise take the mana and
	// start the cooldown for nothing. `PressRefusalLine` says so when it refuses.
	if (Params.bPlacesTrap
		&& !ACataclysmMinion::RowTrapCanBePlaced(ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar(),
												 RowForItsTrap().Slot))
	{
		return false;
	}

	// THE BASE'S ANSWER FIRST, so a skill that cannot be paid for is refused for
	// that reason rather than for a condition it also happens to fail. The order
	// decides which of the two the player is told about.
	//
	// THE ACTOR INFORMATION THE ENGINE HANDED IN, and not this instance's own.
	// This runs before the ability is active, and `GetCurrentActorInfo` is not
	// guaranteed to be set then.
	return RequirementsAreMet(ActorInfo);
}

// ==========================================================================
// Conditions on activation -- the `Requires` column
// ==========================================================================

bool UCataclysmSkillTemplate::RequiresCondition(const TCHAR* Condition) const
{
	if (Params.Requires.IsEmpty())
	{
		return false;
	}

	// COMMA SEPARATED AND MORE THAN ONE MAY BE NAMED, which the parameter's own
	// header says. No designed row names two today; the Spear's Nail Down is the
	// nearest, at one.
	TArray<FString> Named;
	Params.Requires.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
	for (const FString& One : Named)
	{
		if (One.TrimStartAndEnd().Equals(Condition, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

float UCataclysmSkillTemplate::RequirementReachCm() const
{
	// A SKILL THAT REACHES OUT STATES A RANGE AND ONE THAT HITS AROUND ITSELF
	// STATES A RADIUS, and the condition has to be judged over whichever of the
	// two the skill actually covers. Flashpoint darts fourteen metres and states
	// `Range=14`; Touch Off rings eight metres around the caster and states
	// `Radius=8`. Asking about the wrong one would let Touch Off be used on
	// something it cannot touch.
	//
	// THE SCALED RADIUS, not the written one, so a character with area of effect
	// may activate on an enemy its widened ring will actually reach.
	return Params.RangeCm > 0.0f ? ScaledRangeCm() : ScaledRadiusCm();
}

bool UCataclysmSkillTemplate::RequirementsAreMet(
	const FGameplayAbilityActorInfo* ActorInfo) const
{
	if (Params.Requires.IsEmpty())
	{
		return true;
	}

	const AActor* Self = ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar();
	if (!Self)
	{
		// No avatar, so nothing can be judged. Refusing here would make every
		// conditional skill unusable in a state the ability system reaches
		// briefly during setup; allowing it leaves the decision to activation.
		return true;
	}

	// `RearHit` IS DELIBERATELY ABSENT FROM THIS FUNCTION. See the header: it is
	// a condition on what a running buff reacts to, not on whether the buff may
	// be cast, so it gates nothing here.
	//
	// NOT FOR A COPY CAST FROM ANOTHER PLACE, a trap's (2026-12-23): its user pressed nothing, and an enemy may set the trap
	// off while they run. Moving still costs the bonus afterwards.
	if (RequiresCondition(TEXT("Stationary")) && !bFreeRepeatHasOrigin)
	{
		// THE GREATSWORD'S UNBROKEN, "Plant yourself". Only the casting half is
		// judged here; what moving takes from its bonus is
		// `UCataclysmSelfBuffSkill::StandingBeat`'s.
		if (!Self->GetVelocity().IsNearlyZero())
		{
			return false;
		}
	}

	const bool bNeedsTarget = RequiresCondition(TEXT("Target"));
	const bool bNeedsBurning = RequiresCondition(TEXT("Burning"));
	if (!bNeedsTarget && !bNeedsBurning)
	{
		return true;
	}

	const float ReachCm = RequirementReachCm();
	if (ReachCm <= 0.0f)
	{
		// A skill demanding a target and stating no reach to find one in. The
		// generator cannot catch this, because the two columns are independent.
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' requires '%s' and states neither a range nor a radius to "
				 "look for one in, so it can never be used."),
			*SkillName, *Params.Requires);
		return false;
	}

	// THE AVATAR'S WORLD AND NOT THE ABILITY'S. This runs before the ability is
	// active, and an ability that has not been activated has no world of its
	// own, so asking it would find nobody and refuse every conditional skill.
	//
	// ROUND THE PLACE IT IS CAST FROM: a trap's or a gadget's copy asks round the trap or the gadget (2026-12-23).
	TArray<AActor*> Nearby = UCataclysmTargeting::FindEnemiesInSphere(
		Self->GetWorld(), Self, bFreeRepeatHasOrigin ? FreeRepeatOrigin : Self->GetActorLocation(), ReachCm);
	// A MOVE GOES TO AN ENEMY THE GAME CHOOSES, AND NEVER TO ONE BEHIND A WALL (`UCataclysmMovementSkill::
	// RequiredEnemyFrom`), so with no other in reach it is refused here and costs nothing. A skill that strikes round
	// the caster goes nowhere and asks no sight. 2026-12-22.
	if (Cast<UCataclysmMovementSkill>(this))
	{
		Nearby.RemoveAll([Self](const AActor* One) { return !UCataclysmMovement::CanSee(Self, One); });
	}
	if (Nearby.IsEmpty())
	{
		// UNLESS A ROW SENDS THE MOVE TO THE AIMED POINT WHEN NO ENEMY IS IN REACH: Emberhaul's skill enchantment
		// (DEM-AXE-M-3, 2026-12-12), "can be thrown at a wall or the ground within 12 meters when no enemy is in line,
		// hauling you to that point". `ConditionalDestination` already falls back to the aimed point. Not a move
		// that needs a burning enemy, whose destination is that creature.
		const UCataclysmMovementSkill* Move = Cast<UCataclysmMovementSkill>(this);
		return Move && !bNeedsBurning
			&& Move->GoesToTheAimWithoutATarget(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
	}

	if (!bNeedsBurning)
	{
		return true;
	}

	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	if (!Burn.IsValid())
	{
		// The tag vocabulary has no burn, which means the generated tag list is
		// older than the design. Refusing every consuming skill for that would
		// be a worse failure than allowing them, and the burn itself would
		// already be broken everywhere else.
		return true;
	}

	for (AActor* One : Nearby)
	{
		if (UCataclysmSkillEffects::HasTag(One, Burn))
		{
			return true;
		}
	}
	return false;
}

// ==========================================================================
// A kill this character made
// ==========================================================================

int32 UCataclysmSkillTemplate::NoteKill(AActor* Killer, const AActor* Victim)
{
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Killer);
	if (!AbilitySystem)
	{
		return 0;
	}

	// ASKED OF THE RUNNING ABILITIES RATHER THAN HELD AS STATE, which is the
	// route `HeldConsumeSpreadRadiusCm` already takes for the Sword's Ashen
	// Edge. A buff that lasts IS an active ability for as long as it lasts, so
	// there is nothing to register and nothing to clear when it ends, is
	// cancelled, or its owner dies.
	int32 Told = 0;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		if (UCataclysmSelfBuffSkill* Buff =
				Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()))
		{
			Buff->NoteKillOf(Victim);
			++Told;
		}
		// AND A FLICKER COUNTING THE DEATHS DURING IT, the second listener. Issue #2885, the Death draft's N6 and N10,
		// slice DS3: the Sword's Danse Macabre, "every enemy that dies during the dance gives you 5 Fervour and adds half
		// a second to it". Counted only when it took the death into account, so a move that counts nothing tells
		// nobody; every self buff is still counted as before, whether or not it counts kills.
		else if (UCataclysmMovementSkill* Move =
					 Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance()))
		{
			Told += Move->NoteADeathWhileItRuns(Victim) ? 1 : 0;
		}
	}

	return Told;
}

float UCataclysmSkillTemplate::FervourHeldBy(const AActor* Who)
{
	// NO POOL, NOTHING HELD: every creature and every minion. Issue #2885, N7.
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
	return AbilitySystem ? AbilitySystem->FervourCountedAsHeld() : 0.0f;
}

void UCataclysmSkillTemplate::RecountFervourHeld(const AActor* Who)
{
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return;
	}

	// THE SAME WALK `NoteKill` MAKES.
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		UCataclysmSelfBuffSkill* Buff =
			Spec.IsActive() ? Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Buff && UCataclysmShapeParamRows::ListHolds(Buff->Params.ScalingSource, TEXT("Fervour")))
		{
			Buff->RecountItsUnits();
		}
	}
}

bool UCataclysmSkillTemplate::ARunningBuffHoldsFervour(const AActor* Who)
{
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return false;
	}

	// THE SAME WALK `NoteKill` MAKES. Issue #2885, N8: Cold Blood's `HoldsFervour=1`.
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		const UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance());
		if (Buff && Buff->Params.bHoldsFervour)
		{
			return true;
		}
	}
	return false;
}

bool UCataclysmSkillTemplate::IsImmuneTo(const AActor* Who,
										 const FString& Effect)
{
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem || Effect.IsEmpty())
	{
		return false;
	}

	// THE REAPER CANNOT GO MAD: the owner's rule is that it attacks only the player, so a madness would change nothing about
	// it and still be paid for (the Avatar of Madness' page, 2026-12-22).
	if (Effect == TEXT("Madness"))
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Who);
		if (Creature && Creature->HuntsOnlyThePlayer())
		{
			return true;
		}
	}

	// WHAT ANOTHER CHARACTER'S SKILL GRANTED IT, FIRST. Issue #1833 group E part
	// 4c: an ally inside an aura that makes its caster immune. HERE, so every
	// caller of this function sees it; a minion runs no skill of its own, and
	// this list is the only way it is ever immune.
	if (const UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		if (Cataclysm->HasGrantedImmunityTo(Effect))
		{
			return true;
		}
		// AND THE WAR TREES' THREE IMMUNITY ROWS, each with its conditions judged (slice E1, 2026-11-27):
		// `immune_to_crowd_control`, every effect this function is asked about (Immovable Object, R4: "While above 50%
		// health, you are immune to crowd control"); `immune_to_stun` (Unbroken, Juggernaut); `immune_to_stagger`
		// (Juggernaut's "cannot be staggered", asked by `UCataclysmSkillEffects::ApplyStagger`). Read as
		// `immune_to_slow` below is; nothing that lookup reaches asks this function, so it cannot recurse.
		const FGameplayTagContainer NoTags;
		if (Cataclysm->StatForSkill(FName(TEXT("immune_to_crowd_control")), NoTags, 0.0f) > 0.0f
			|| (Effect.Equals(TEXT("Stun"), ESearchCase::IgnoreCase)
				&& Cataclysm->StatForSkill(FName(TEXT("immune_to_stun")), NoTags, 0.0f) > 0.0f)
			|| (Effect.Equals(TEXT("Stagger"), ESearchCase::IgnoreCase)
				&& Cataclysm->StatForSkill(FName(TEXT("immune_to_stagger")), NoTags, 0.0f) > 0.0f))
		{
			return true;
		}
		// AND A FEAR THAT EATING REMOVED A MOMENT AGO: Iron Stomach of The Maw's tree (2026-12-22). Every other effect it removes
		// is refused by `UCataclysmDebuffs::RefusedByARow`.
		if (Effect.Equals(TEXT("Fear"), ESearchCase::IgnoreCase)
			&& UCataclysmMawPrey::RefusesTheEffect(Who, UCataclysmFear::FearedTag()))
		{
			return true;
		}
		// AND "YOU CANNOT BE PULLED, PUSHED OR KNOCKED DOWN": Dense Matter of the Singularity's tree (2026-12-22). A pull
		// and a push are one displacement, and a steady pull asks for it too (`RefusesToBeMoved`).
		if ((Effect.Equals(TEXT("Displacement"), ESearchCase::IgnoreCase)
			 || Effect.Equals(TEXT("Knockdown"), ESearchCase::IgnoreCase))
			&& Cataclysm->StatForSkill(FName(UCataclysmEnemyMoves::CannotBeMovedStat), NoTags, 0.0f) > 0.0f)
		{
			return true;
		}
		// AND A ROW THAT MAKES THE CHARACTER IMMUNE TO SLOWS, `immune_to_slow`: Ringed in Bone, "nothing lowers your
		// Movement Speed except using a skill" while five or more of your minions are within 6 metres. The Death trees'
		// slice C6d1 (2026-11-25), as ruled (a): read HERE, the one function every slow check goes through, bundle 1's
		// player movement refresh included. With its conditions judged; nothing that lookup reaches asks this function, so
		// it cannot recurse.
		if (Effect.Equals(TEXT("Slow"), ESearchCase::IgnoreCase)
			&& Cataclysm->StatForSkill(FName(TEXT("immune_to_slow")), FGameplayTagContainer(), 0.0f) > 0.0f)
		{
			return true;
		}
		// AND A ROW THAT SAYS NOTHING MAY LOWER THE CHARACTER'S SPEED, `movement_speed_reduction_suppressed`: the Ravager's
		// Unstoppable ("nothing lowers your Movement Speed" while an enemy is within 4 metres), Nothing Moves You (the same
		// at 50 or more Fervour) and Relentless. The Death
		// trees' slice C6d2 (2026-11-25), ruled by the coordinating session as a fix to bundle 1's ruling that an
		// immunity to Slow works everywhere: until then a War aura's movement reduction, which only this function's
		// answer drops, still slowed their holders. Asked as `ACataclysmPlayerCharacter::RefreshMovementSpeed` asks it, with
		// its conditions judged and the attribute as the answer when no row states it, because Relentless's row has
		// no condition and is folded into the attribute. That reader is unchanged.
		if (Effect.Equals(TEXT("Slow"), ESearchCase::IgnoreCase))
		{
			const FGameplayAttribute Suppressed =
				UCataclysmCombatAttributeSet::GetMovementSpeedReductionSuppressedAttribute();
			const float Held = Cataclysm->HasAttributeSetForAttribute(Suppressed)
				? Cataclysm->GetNumericAttribute(Suppressed)
				: 0.0f;
			if (Cataclysm->StatForSkill(FName(TEXT("movement_speed_reduction_suppressed")), FGameplayTagContainer(),
										Held) > 0.0f)
			{
				return true;
			}
		}
	}

	// AND 100 OR MORE CROWD CONTROL RESISTANCE, which lets nothing it shortens land and so is an immunity like any other.
	// The owner's Ravager tree edit of 2026-12-21, Nothing Moves You: "when any immunity of yours stops an enemy's crowd
	// control". HERE, so every function that applies crowd control hears it and tells the character what it refused. NOT A
	// STAGGER, which resistance does not shorten (ruled 2026-09-23), AND NOT A SLOW, which is no crowd control. The
	// resistance asks nothing of this function, so it cannot recurse.
	if (!Effect.Equals(TEXT("Stagger"), ESearchCase::IgnoreCase) && !Effect.Equals(TEXT("Slow"), ESearchCase::IgnoreCase)
		&& UCataclysmSkillEffects::AfterCrowdControlResistance(Who, 1.0f) <= 0.0f)
	{
		return true;
	}

	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		// EVERY RUNNING SKILL, NOT ONLY SELF BUFFS. Unbroken is a self buff and
		// Inexorable is a Movement skill that runs for three seconds; asking only
		// one shape would have covered one of the two rows this was written for.
		const UCataclysmSkillTemplate* Running =
			Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (!Running || Running->Params.Immune.IsEmpty())
		{
			continue;
		}

		// AN AURA SET ON AN ENEMY GIVES ITS CASTER NONE OF ITS IMMUNITIES: Living Pyre's skill enchantment, DEM-FST-U-4,
		// 2026-12-14, "but you gain none of its immunities or healing".
		const UCataclysmAuraSkill* RunningAura = Cast<UCataclysmAuraSkill>(Running);
		if (RunningAura && RunningAura->IsSetOnAnEnemy())
		{
			continue;
		}

		// "WHILE YOU STAND STILL YOU ... CANNOT BE STAGGERED": Unbroken's immunity rests while its holder walks, as its bonus
		// falls, and is back when they stand. 2026-12-23.
		const UCataclysmSelfBuffSkill* RunningBuff = Cast<UCataclysmSelfBuffSkill>(Running);
		if (RunningBuff && RunningBuff->GrowsWhileStanding() && RunningBuff->HolderMoves())
		{
			continue;
		}

		// COMMA SEPARATED, LIKE `ForcedMovement` IS. A row writes
		// `Immune=Stun, Knockdown` when it means two and `Immune=CrowdControl`
		// when it means all of them.
		TArray<FString> Named;
		Running->Params.Immune.ParseIntoArray(Named, TEXT(","));

		for (FString One : Named)
		{
			One.TrimStartAndEndInline();
			if (One.Equals(Effect, ESearchCase::IgnoreCase)
				|| One.Equals(TEXT("CrowdControl"), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
	}

	return false;
}

int32 UCataclysmSkillTemplate::NoteBlowTaken(AActor* Defender, AActor* Striker,
											 bool bWasMelee,
											 bool bWasDamageOverTime,
											 float DealtToHealth)
{
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Defender);
	if (!AbilitySystem)
	{
		return 0;
	}

	// THE SAME SHAPE AS `NoteKill` AND `NoteBlowLanded`, and for the same reason
	// both of those give: a buff that lasts IS an active ability for as long as
	// it lasts, so asking the running abilities beats registering and
	// unregistering something.
	//
	// A THIRD FUNCTION RATHER THAN A FLAG ON THE SECOND. A blow landed and a blow
	// taken are opposite events with different arguments -- one carries where it
	// hit, the other carries who threw it -- and a shared entry point taking
	// "which direction" would put the two one argument apart.
	//
	// THE RUNNING SKILLS ARE COPIED OUT FIRST, AND THE COPY IS WALKED (2026-12-24). What a skill told below does can give
	// this character a further ability before it returns: a held Backswing cuts the striker, the cut is a hit, and the hit
	// makes a gadget cast a skill (`UCataclysmTriggeredSkill::Trigger`). A list that is full moves to other memory when
	// one is added, and a walk over the list itself would go on in memory already given back. One that has ended by its
	// turn is not told, and one given meanwhile was not running when the blow landed.
	int32 Told = 0;
	const TArray<TWeakObjectPtr<UGameplayAbility>> Running(RunningSkillsOf(Defender, /*bARepeatingStrikeCounts=*/false));
	for (const TWeakObjectPtr<UGameplayAbility>& Each : Running)
	{
		// WHICH SKILLS ARE RUNNING IS `IsRunning`'S RULE, and a repeating Strike is not told: no row asks one to hear a
		// blow. The three kinds below are the three it counts, so a skill reaching them is one this loop told before
		// the rule moved (2026-12-04).
		UGameplayAbility* const Skill = Each.Get();
		if (!Skill || !Skill->IsActive())
		{
			continue;
		}

		if (UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Skill))
		{
			Buff->NoteBlowTaken(Striker, bWasMelee, bWasDamageOverTime,
								DealtToHealth);
			++Told;
		}

		// AND A SWING BEING HELD COUNTS IT. The Greatsword's The Whole Weight:
		// "every hit you take during the wind-up adds 8% more damage to what
		// follows." Issue #1141.
		//
		// IN THE SAME LOOP RATHER THAN IN A SECOND SEARCH, because the question
		// is the same one -- which of this character's running abilities cares
		// that it was just struck -- and the answer is read off the same list.
		//
		// EVERY HIT, BUT NOT A TICK OF DAMAGE OVER TIME (ruled 2026-12-17, reversing
		// #1141's reading). "Every hit you take" is read as the owner's
		// consistency rule of 2026-12-16 reads Thorns, and as Living Pyre reads the
		// same words below. Burning Wrath above makes its own choice for its own
		// sentence, "any enemy that strikes you in MELEE", which is why the two
		// arguments are handed on to it.
		//
		// `NoteBlowTakenWhileHolding` IS WHAT DECIDES, not this loop: a Strike
		// that is not being held counts nothing, which is every Strike in the
		// game but two.
		if (UCataclysmStrikeSkill* Swing = Cast<UCataclysmStrikeSkill>(Skill))
		{
			if (Swing->IsHoldingASwing() && !bWasDamageOverTime)
			{
				// WITH WHO STRUCK AND WHETHER IN MELEE, which Backswing's cut reads (DEM-GS-H-5, 2026-12-19).
				Swing->NoteBlowTakenWhileHolding(Striker, bWasMelee);
				++Told;
			}
		}

		// AND A RUNNING AURA COUNTS IT AND MAY GIVE HEALTH BACK FOR IT. The
		// Fist's Living Pyre: "every hit you take raises the pyre's fire damage
		// by 8% with no cap, and returns health equal to 25% of the damage that
		// hit dealt." Issue #1162.
		//
		// THE AURA DECIDES WHAT TO DO WITH IT, not this loop. An aura whose row
		// names neither `ScalingSource=HitTaken` nor `HealthFromHitTaken` counts
		// the blow and does nothing with the count, which is Conflagration.
		//
		// HITS ONLY, NOT A TICK OF DAMAGE OVER TIME (ruled 2026-12-17): "every hit you take", read as the owner's
		// consistency rule of 2026-12-16 reads Thorns, so a burn ticking on the caster neither grows the pyre nor gives
		// health back. The same on the enemy a row sets it on, below.
		if (UCataclysmAuraSkill* Ring = Cast<UCataclysmAuraSkill>(Skill))
		{
			if (!bWasDamageOverTime)
			{
				Ring->NoteBlowTaken(DealtToHealth);
				++Told;
			}
		}
	}

	// AND AN AURA SOMEBODY ELSE SET ON THIS DEFENDER COUNTS THE BLOW: Living Pyre's skill enchantment, DEM-FST-U-4,
	// 2026-12-14, "each hit it takes adds 8%". The defender does not own that aura, so the loop above cannot reach it.
	for (const TWeakObjectPtr<UCataclysmAuraSkill>& Weak : UCataclysmAuraSkill::SetOnEnemies)
	{
		UCataclysmAuraSkill* Pyre = Weak.Get();
		if (Pyre && Pyre->Host.Get() == Defender && !bWasDamageOverTime)
		{
			Pyre->NoteBlowTakenByItsHost();
			++Told;
		}
	}

	return Told;
}

bool UCataclysmSkillTemplate::IsRunning(const FGameplayAbilitySpec& Spec, bool bARepeatingStrikeCounts)
{
	if (!Spec.IsActive())
	{
		return false;
	}

	const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
	if (Cast<UCataclysmSelfBuffSkill>(Instance) || Cast<UCataclysmAuraSkill>(Instance))
	{
		return true;
	}

	if (const UCataclysmStrikeSkill* Swing = Cast<UCataclysmStrikeSkill>(Instance))
	{
		// HELD, OR REPEATING WHEN THE CALLER COUNTS IT. A Strike that swings once ends in the frame it starts, so an
		// active one that is neither is in the middle of that frame and is not running in any sense a row means.
		const bool bRepeats = Swing->Params.Duration > 0.0f && Swing->Params.Interval > 0.0f;
		return Swing->IsHoldingASwing() || (bARepeatingStrikeCounts && bRepeats);
	}

	return false;
}

TArray<UGameplayAbility*> UCataclysmSkillTemplate::RunningSkillsOf(const AActor* Who, bool bARepeatingStrikeCounts)
{
	TArray<UGameplayAbility*> Running;
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return Running;
	}

	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (IsRunning(Spec, bARepeatingStrikeCounts))
		{
			Running.Add(Spec.GetPrimaryInstance());
		}
	}
	return Running;
}

int32 UCataclysmSkillTemplate::NoteBlowLanded(AActor* Attacker,
											  AActor* Target,
											  const FVector& Where,
											  bool bFromBehind,
											  bool bCritical,
											  const UGameplayAbility* BySkill,
											  int32 ByUse,
											  const FString& BlowStates)
{
	// A WEAPON WAITING ON THE ATTACKER IS BURIED IN WHAT THIS BLOW STRUCK (Hungering Soul's skill enchantment,
	// DTH-WND-H-4, 2026-12-14). Nothing for an attacker with none waiting, which is every attacker without the row.
	UCataclysmWaitingWeapon::LodgeOnBlow(Attacker, Target, bCritical);

	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Attacker);
	if (!AbilitySystem)
	{
		return 0;
	}

	// THE SAME SHAPE AS `NoteKill` DIRECTLY ABOVE, and for the same reason: a
	// buff that lasts IS an active ability for as long as it lasts, so asking the
	// running abilities beats registering and unregistering something.
	//
	// A SECOND FUNCTION RATHER THAN A FLAG ON THE FIRST. A kill and a landed blow
	// are different events -- one skill counts kills to grow its bonus and
	// another cracks the ground under every blow -- and a shared entry point
	// taking "which kind" would put the two one argument apart.
	//
	// AND THE ACTIVE ONES ARE COPIED OUT FIRST, as `NoteBlowTaken` copies them and for the reason written there: Martyr's
	// Ember spends its store in a blow of its own, and that blow can give the attacker a further ability.
	TArray<TWeakObjectPtr<UGameplayAbility>> Running;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (Spec.IsActive())
		{
			Running.Add(Spec.GetPrimaryInstance());
		}
	}

	int32 Told = 0;
	for (const TWeakObjectPtr<UGameplayAbility>& Each : Running)
	{
		UGameplayAbility* const Skill = Each.Get();
		if (!Skill || !Skill->IsActive())
		{
			continue;
		}

		if (UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Skill))
		{
			// WITH WHICH USE OF WHICH SKILL IT WAS, which Martyr's Ember's echo reads (DEM-FST-P-3, 2026-12-19).
			Buff->NoteBlowLandedInUse(Target, Where, bFromBehind, bCritical, BySkill, ByUse, BlowStates);
			++Told;
		}
		// AND A SUMMON THAT LETS ITS MINIONS OUT BY ITS CASTER'S HITS (Grave Mouth, DTH-STF-S-6, 2026-12-19): one at the
		// enemy struck. Not counted in what this returns, which is the self buffs told.
		else if (UCataclysmSummonSkill* Summon = Cast<UCataclysmSummonSkill>(Skill))
		{
			Summon->ReleaseAtTheStruck(Target);
		}
	}

	return Told;
}

int32 UCataclysmSkillTemplate::NoteCriticalStrikeLanded(AActor* Striker, AActor* Struck, const UGameplayAbility* BySkill)
{
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Striker);
	if (!AbilitySystem)
	{
		return 0;
	}

	// THE RUNNING BUFFS STATING `StrikesOnCritical`, GATHERED BEFORE ANY IS TOLD, because a buff told strikes, and a blow
	// can change what its striker holds; the list walked is then a copy, not the ability system's own. The shape of
	// `NoteBlowLanded` above otherwise: a buff that lasts is an active ability for as long as it lasts.
	TArray<UCataclysmSelfBuffSkill*> Listening;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}
		UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance());
		if (Buff && Buff->Params.bStrikesOnCritical)
		{
			Listening.Add(Buff);
		}
	}

	int32 Told = 0;
	for (UCataclysmSelfBuffSkill* Buff : Listening)
	{
		if (IsValid(Buff))
		{
			Buff->CriticalStrikeLanded(Struck, BySkill);
			++Told;
		}
	}
	return Told;
}

// ==========================================================================
// Returning a cooldown
// ==========================================================================

bool UCataclysmSkillTemplate::AtNoHealth(const AActor* Actor)
{
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Actor);
	if (!AbilitySystem)
	{
		return false;
	}

	const FGameplayAttribute Health =
		UCataclysmVitalAttributeSet::GetHealthAttribute();
	if (!AbilitySystem->HasAttributeSetForAttribute(Health))
	{
		return false;
	}

	return AbilitySystem->GetNumericAttribute(Health) <= 0.0f;
}

bool UCataclysmSkillTemplate::RefundCooldown()
{
	if (Params.RefundsCooldown.IsEmpty())
	{
		return false;
	}

	// WHICH SLOT'S COOLDOWN. `Self` is this skill's own, whichever slot it was
	// granted into; `Movement` is that slot's, whatever skill happens to be in
	// it. Those are the only two values `REFUND_TARGETS` in
	// `tools/generate_datatables.py` allows.
	//
	// SINCE ISSUE #837 LAYER 3 A COOLDOWN IS KEPT BY THE KEY ITS SKILL SITS ON ("Each skill its own cooldown", the
	// owner, 2026-10-25), so `Self` is this skill's key's tag, and `Movement` names the skill MADE for the Movement
	// slot (O1), whichever key it sits on: `CooldownTagsOfSkillsDesignedFor`. Nothing moved, the tag as before.
	FGameplayTagContainer Tags;
	if (Params.RefundsCooldown.Equals(TEXT("Movement"), ESearchCase::IgnoreCase))
	{
		const UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
		if (Cataclysm)
		{
			Tags = Cataclysm->CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot::Movement);
		}
		else if (UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement).IsValid())
		{
			Tags.AddTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement));
		}
	}
	else if (Params.RefundsCooldown.Equals(TEXT("Self"), ESearchCase::IgnoreCase))
	{
		const FGameplayTag Own = UCataclysmSkillSlots::CooldownTag(Slot);
		if (Own.IsValid())
		{
			Tags.AddTag(Own);
		}
	}
	else
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' says it refunds the '%s' cooldown, which is neither Self "
				 "nor Movement, so nothing was returned."),
			*SkillName, *Params.RefundsCooldown);
		return false;
	}

	// TAKEN OFF BY TAG, WHICH IS HOW IT WENT ON.
	// `UCataclysmGameplayAbility::ApplyCooldown` builds a duration effect that
	// grants the slot's tag and nothing else, so removing every effect granting
	// that tag is exactly undoing it.
	int32 Removed = 0;
	for (const FGameplayTag& Tag : Tags)
	{
		const int32 RemovedHere =
			UCataclysmSkillEffects::RemoveEffectsGranting(Avatar(), Tag);
		if (RemovedHere > 0)
		{
			UE_LOG(LogCataclysm, Verbose,
				TEXT("'%s' returned the %s cooldown."), *SkillName, *Tag.ToString());
		}
		Removed += RemovedHere;
	}
	return Removed > 0;
}

// ==========================================================================
// Applied status effects -- the Wand's verb
// ==========================================================================

TArray<FGameplayTag> UCataclysmSkillTemplate::NamedEffectTags() const
{
	TArray<FGameplayTag> Tags;
	if (Params.Effect.IsEmpty())
	{
		return Tags;
	}

	// COMMA SEPARATED, because Anathema writes `Effect=Shred, Madness` --
	// "laying every curse you know on it". Read as one name, that row named an
	// effect called "Shred, Madness" which no sheet has, and granted nothing.
	// `Status.Debuff.Stun` AND NOT `State.Stunned`, WHICH IS WHAT THIS COMPARED
	// UNTIL ISSUE #1195. Both tags exist and they are different things:
	// `Status.Debuff.Stun` is the row generated from the Debuffs sheet, which is
	// what a skill cell naming an effect resolves to, and `State.Stunned` is
	// the tag that actually stops a character acting. Comparing one against
	// the other meant this branch never ran, so the four rows writing
	// `Effect=Stun` WERE granted a plain tag by the curse path -- harmless
	// only because nothing reads `Status.Debuff.Stun`.
	const FGameplayTag StunStatus =
		UCataclysmSkillShapes::StatusTagFor(TEXT("Stun"));

	TArray<FString> Named;
	Params.Effect.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
	for (const FString& One : Named)
	{
		const FGameplayTag Tag =
			UCataclysmSkillShapes::StatusTagFor(One.TrimStartAndEnd());
		if (!Tag.IsValid())
		{
			continue;
		}

		// A STUN IS LEFT OUT, and letting one through would be a fault rather
		// than a gap. `UCataclysmSkillEffects::ApplyStun` carries three rules the
		// design states -- a damage threshold, five seconds of immunity after one
		// lands, and bosses immune outright -- and granting `Status.Debuff.Stun` as a
		// plain tag walks past all three.
		//
		// THE FOUR SKILLS THAT WRITE `Effect=Stun` BESIDE A `StunSeconds` ARE
		// STUNNED BY `ApplyStunTo` INSTEAD, which is a rider on HitTargets and
		// goes through ApplyStun with all three rules. Until issue #1195 that
		// number was read by nothing and none of the four stunned at all; this
		// line is what keeps them from ALSO being stunned by the wrong route.
		if (StunStatus.IsValid() && Tag == StunStatus)
		{
			continue;
		}

		// AND SO IS ANYTHING THAT IS DAMAGE OVER TIME. `ApplyDamageOverTime` is
		// the path for burn and bleed and works out a per-tick amount from the
		// hit that caused it; granting the tag instead would leave a target
		// bleeding for nothing. `bUsable` is the sheet's own answer to "is this
		// row damage over time": true only for a row carrying both a duration
		// and a per-tick amount. The Crossbow's Bolt Turret writes `Effect=Bleed`.
		if (UCataclysmSkillEffects::NumbersForEffectTag(Tag).bUsable)
		{
			continue;
		}

		Tags.AddUnique(Tag);
	}
	return Tags;
}

float UCataclysmSkillTemplate::AppliedEffectSeconds(
	const FGameplayTag& EffectTag) const
{
	// A SKILL'S OWN EFFECT TIME, lengthened by `skill_duration`. Issue #1833:
	// "Your support ability duration is increased" reaches Hex of Cinders' and
	// Quarry's effect, ruled 2026-09-30.
	if (Params.EffectDuration > 0.0f)
	{
		return Params.EffectDuration * OwnDurationMultiplier(/*bIsBuff=*/false);
	}

	// THE SHEET'S OWN FIGURE AND NOT A NUMBER WRITTEN HERE. Foul Wake states
	// `Effect=Shred` and no duration at all; the Status Effects sheet gives
	// Shred six seconds, which is exactly what that row's sentence says.
	return UCataclysmSkillEffects::NumbersForEffectTag(EffectTag).DurationSeconds
		* OwnDurationMultiplier(/*bIsBuff=*/false);
}

float UCataclysmSkillTemplate::PinSecondsStatedBy(const FCataclysmSkillShapeParams& Row)
{
	TArray<FString> Moves;
	Row.ForcedMovement.ParseIntoArray(Moves, TEXT(","), /*InCullEmpty=*/true);
	const bool bPins = Moves.ContainsByPredicate([](const FString& One)
	{
		return One.TrimStartAndEnd().Equals(TEXT("Pin"), ESearchCase::IgnoreCase);
	});
	return bPins ? Row.ForcedMovementDuration : 0.0f;
}

void UCataclysmSkillTemplate::TeachTheRowsEffectsTo(ACataclysmMinion* Minion) const
{
	if (!Minion)
	{
		return;
	}

	// THE NAMED EFFECTS, as the summon path taught them since issue #2885 (Bone Choir's mages' Cripple).
	Minion->EffectTagsItsBlowsLay.Reset();
	Minion->EffectSecondsItsBlowsLay.Reset();
	for (const FGameplayTag& EffectTag : NamedEffectTags())
	{
		Minion->EffectTagsItsBlowsLay.Add(EffectTag);
		Minion->EffectSecondsItsBlowsLay.Add(AppliedEffectSeconds(EffectTag));
	}
	Minion->EffectMagnitudeItsBlowsLay = Params.EffectMagnitude;
	Minion->EffectDamageTypeItsBlowsLay = DamageTypeName();

	// AND A PIN THE ROW STATES, for its `ForcedMovementDuration`: Ballista's bolts, "pinning struck enemies in place for 1
	// second" (2026-12-23). The one forced movement a machine lays; the others move an enemy to or from the skill's user.
	Minion->PinSecondsItsBlowsLay = PinSecondsStatedBy(Params);

	// AND EACH DAMAGE OVER TIME THE ROW NAMES, which `NamedEffectTags` leaves out because it is laid through
	// `ApplyDamageOverTime` and not granted as a tag. The same reading of the cell: comma separated, trimmed, a name no
	// sheet carries skipped, and `bUsable` the sheet's answer to "is this damage over time". The Bolt Turret's
	// `Effect=Bleed`, "applying bleed on each hit", the Saboteur rework's slice (a), 2026-12-02.
	//
	// UNDER THE AILMENT'S OWN TAG, `Keyword.DoT.Bleed`, WHERE THE ROW NAMES AN AILMENT. `StatusTagFor` gives the name
	// tag, `Status.DoT.Bleed`, which reaches the same sheet row, so the figures were right; but every rule that knows a
	// bleed asks for the ailment's tag (`UCataclysmDebuffs::BleedTag`, the strongest-wins refresh, immunity), so a bleed
	// laid under the name tag was a second, separate effect nothing recognised as one. Found by the Saboteur rework's
	// Unreal window of 2026-12-03. A name no ailment has keeps the name tag, as before.
	Minion->DamageOverTimeTagsItsBlowsLay.Reset();
	TArray<FString> Named;
	Params.Effect.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
	for (const FString& One : Named)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(One.TrimStartAndEnd());
		const FGameplayTag Tag = Kind
			? FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false)
			: UCataclysmSkillShapes::StatusTagFor(One.TrimStartAndEnd());
		if (Tag.IsValid() && UCataclysmSkillEffects::NumbersForEffectTag(Tag).bUsable)
		{
			Minion->DamageOverTimeTagsItsBlowsLay.AddUnique(Tag);
		}
	}
}

FName UCataclysmSkillTemplate::DamageTypeName() const
{
	return UCataclysmDamageCalculation::DamageTypeFromTags(SkillTags);
}

bool UCataclysmSkillTemplate::BlowLandedOn(const AActor* Target) const
{
	// ABSENT FROM THE EVADED LIST IS THE ANSWER, AND THAT ORDER IS THE POINT.
	// See the header: a target this skill never sent a blow at is not in the
	// list either, and answers "landed" -- which is what keeps a Support skill
	// dealing no damage able to curse and to shove.
	//
	// AND NO BLOW OF A USE THAT DEALS NO DAMAGE LANDED: the Nth attack of a worn
	// "every Nth attack" row lands no hit, so its stated effects -- a stun, a
	// shove, a curse -- reach nobody. Issue #1833, phase 2, ruled 2026-09-24.
	// A Support skill dealing no damage is not an attack, so it is never that
	// use and keeps cursing and shoving as above.
	return !bThisUseDealsNoDamage && !EvadedLastBlow.Contains(Target);
}

int32 UCataclysmSkillTemplate::ApplyNamedEffectsTo(AActor* Target,
												  float DurationScale,
												  const TOptional<bool>& BlowWasCritical) const
{
	if (!IsValid(Target) || DurationScale <= 0.0f)
	{
		return 0;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	// STUNS AND DAMAGE OVER TIME ARE ALREADY GONE. `NamedEffectTags` drops both,
	// so every caller of it gets the same rule rather than each remembering.
	const FName Type = DamageTypeName();

	// ONE OF THEM, DRAWN AT RANDOM, WHEN THE ROW SAYS SO. Issue #2580, [N4]: the Chaos aura Unreason lays "one curse
	// drawn at random" each pulse. A draw for every application, so each target of one pulse draws its own. Among the
	// effects kept above, so a stun or a damage over time named beside them is never drawn; the generator refuses a
	// row naming one. Each equally likely; `Cataclysm.SkillEffectPick` pins the place for tests.
	TArray<FGameplayTag> Laying = NamedEffectTags();
	if (Params.EffectPick.Equals(TEXT("Random"), ESearchCase::IgnoreCase) && Laying.Num() > 1)
	{
		const int32 Pinned = CVarCataclysmSkillEffectPick.GetValueOnAnyThread();
		const int32 Pick = Laying.IsValidIndex(Pinned) ? Pinned : FMath::RandRange(0, Laying.Num() - 1);
		const FGameplayTag Drawn = Laying[Pick];
		Laying = {Drawn};
	}

	// "NON-CRITICAL HITS CANNOT INFLICT AILMENTS" (D2-4): an effect that is an ailment of the table -- Cripple, Weaken,
	// Shred among those a row names -- is laid by a holder only after a critical blow. The coordinating session ruled
	// 2026-12-18 that the blow is this use's last resolved blow on this target, and that a record of another use or of
	// no blow counts as not critical. A caller holding the blow's result hands it over instead.
	bool bBlowWasCritical = false;
	if (BlowWasCritical.IsSet())
	{
		bBlowWasCritical = BlowWasCritical.GetValue();
	}
	else if (const UCataclysmAbilitySystemComponent* Own =
				 Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)))
	{
		bBlowWasCritical = Own->BlowOfUseWasCritical(UseNumber, Target);
	}
	const bool bMayLayAilments = CataclysmChanceRolls::HitMayInflictAilments(Self, bBlowWasCritical);

	int32 Applied = 0;
	for (const FGameplayTag& EffectTag : Laying)
	{
		if (!bMayLayAilments && UCataclysmAilments::KindWithTag(EffectTag))
		{
			continue;
		}

		const float Seconds = AppliedEffectSeconds(EffectTag) * DurationScale;
		if (Seconds <= 0.0f)
		{
			// A skill naming an effect that neither it nor the sheet gives a
			// duration. The Staff's Quarry is why this is said out loud rather
			// than passed over: its designed duration is zero and its row
			// carries `EffectDuration=12`, so a row losing that one cell would
			// apply nothing and report nothing.
			UE_LOG(LogCataclysm, Warning,
				TEXT("'%s' names the effect %s, and neither the skill nor the "
					 "Status Effects sheet says how long it lasts, so it "
					 "applies nothing."),
				*SkillName, *EffectTag.ToString());
			continue;
		}

		const FCataclysmMadnessCause Because(UCataclysmSkillLevels::RowThatLevels(this));
		if (UCataclysmSkillEffects::ApplyNamedEffect(
				Self, Target, EffectTag, Seconds, Params.EffectMagnitude, Type))
		{
			++Applied;
		}
	}

	// AND THE CURSE PASSES ON WHEN ITS HOLDER DIES, IF THE ROW SAYS SO. The
	// Wand's Anathema: "anything that dies while damned passes the curse to the
	// nearest living enemy", written as `OnDeath=SpreadDebuff; OnDeathRange=8`.
	//
	// MARKED ONLY WHEN SOMETHING WAS ACTUALLY APPLIED, so a creature that took
	// no curse is not left carrying an instruction with nothing to pass on.
	//
	// `Leap` AND `Release` ARE THE OTHER TWO VALUES `OnDeath` MAY TAKE, and
	// neither is built. The Axe's Harrower leaps a buried axe onward and the
	// Spear's Skewer releases what it pinned; both need a thing to move rather
	// than a tag to copy, which is why they are not handled here.
	if (Applied > 0 && Params.OnDeathRangeCm > 0.0f
		&& UCataclysmShapeParamRows::ListHolds(Params.OnDeath, TEXT("SpreadDebuff")))
	{
		UCataclysmCurseSpread* Mark = UCataclysmCurseSpread::MarkOn(Target, Self, Params.OnDeathRangeCm);

		if (Mark)
		{
			Mark->LaidBy = this;
		}

		// AND WHAT A DEATH UNDER IT PAYS, WHEN THE ROW SAYS SO. Issue #2885, the Death draft's N6, slice DS3: the Sword's
		// Death Warrant, "if it dies while the warrant holds, you gain 10 Fervour and the warrant passes to the nearest
		// enemy within 10 meters". The curses this application laid are what "the warrant holds" asks about, so a
		// creature whose warrant ran out or was cleansed pays nothing when it dies. `MarkOn` clears all three, so a
		// curse that states none -- Anathema's, Quarry's -- leaves none behind.
		if (Mark && Params.KillFervour > 0.0f)
		{
			Mark->KillFervour = Params.KillFervour;
			Mark->SkillName = SkillName;
			Mark->Curses = Laying;
		}
	}

	// AND A CREATURE THAT DIES UNDER IT RISES FOR ITS CASTER, IF THE ROW SAYS SO. Issue #2885, the Death draft's N5,
	// slice DS3: the Greataxe's Death Rattle, "any that dies while it rattles rises at once as a husk, the same husk
	// Shallow Graves raises", written as `OnDeath=Rise; RisesAs=Husk`. Marked only when something was laid, as the
	// spreading curse above is; what rises is read from the Summon row of this skill's damage type that raises the kind.
	if (Applied > 0 && !Params.RisesAs.IsEmpty() && UCataclysmShapeParamRows::ListHolds(Params.OnDeath, TEXT("Rise")))
	{
		if (UCataclysmRisingCurse* const Mark =
				UCataclysmRisingCurse::MarkOn(Target, Self, Params.RisesAs, Type.ToString(), Laying, SnareBanksUpTo()))
		{
			// WHAT RISES ARRIVES IN THIS SKILL'S LOOKS, a second later or eight.
			Mark->LooksAs = LooksAs();
			Mark->DrawnAs = TypeItsEffectsAreDrawnAs();
		}
	}

	return Applied;
}

// ==========================================================================
// Detonating the caster's own minions, and ordering them -- issue #2885
// ==========================================================================

bool UCataclysmSkillTemplate::DetonatesOwnMinions() const
{
	// THE CASTER'S OWN USE, NOT A COPY ANOTHER ACTOR CASTS FROM WHERE IT STANDS: a minion casting The Horde Ascendant's
	// copy, or a gadget its own, stands at the heart of that copy's area and would detonate itself. "A copy detonates none
	// of your minions", the owner's Necromancer tree edit of 2026-12-21; until then only Lit Fuse asked this, and a copy of
	// a skill whose row states `Detonates=1` (Gravebell, Marrow Lance) went through.
	if (!FreeRepeatCastBy.IsExplicitlyNull())
	{
		return false;
	}
	// THE ROW'S KEY, OR LIT FUSE. The finishing of the Death Cataclysm, slice C (2026-11-26), `Necromancer_basic_ch_stem0`:
	// "Your weapon skills that land on one of your own minions detonate it, whatever kind it is."
	if (Params.bDetonates)
	{
		return true;
	}
	// A WEAPON SKILL, NOT THE BASIC ATTACK, a judgement: the basic attack is the one slot the design calls automatic, and
	// is no skill use (ruled 2026-09-14); a Necromancer swinging it beside his minions would pop them all the time.
	return Slot != ECataclysmAbilitySlot::BasicAttack
		&& UCataclysmDetonation::WeaponSkillsDetonateOwnMinions(Avatar());
}

int32 UCataclysmSkillTemplate::DetonateOwnMinionsWhere(TFunctionRef<bool(const AActor&)> IsInside,
													   const AActor* StartedFrom)
{
	AActor* Self = Avatar();

	// ONE GROUP FOR EVERYTHING THIS LANDING DETONATES, its remains and its minions and Mass Grave's chain from them, so an
	// enemy caught in several of their blasts is struck by the first (`FCataclysmStruckOnce`, the shotgun stat ruled
	// 2026-12-05). A caller that has already opened a wider group (a movement skill's two ends, a fanned use's
	// projectiles) keeps it. Put back as it was when this call ends, so no record outlives the group it was made for.
	TGuardValue<TSharedPtr<FCataclysmStruckOnce>> OneGroup(
		DetonationsStruck, DetonationsStruck.IsValid() ? DetonationsStruck : NewGroupRecord());
	// AND THE CASTER'S OWN REMAINS INSIDE THE SAME AREA, BEFORE THE MINIONS' OWN RULE: Mantle of Bone and Festering, "Your
	// weapon skills that land on remains detonate them. Your basic attack does not." The Death finish's slice D
	// (2026-11-26), approved by the coordinating session: every weapon skill's landing reaches this function, and the
	// remains need no `Detonates=1`. AT THE TOP, before slice C's rule for the caster's minions (`DetonatesOwnMinions`,
	// below), as slice C left room for. THE BASIC ATTACK IS LEFT OUT since the owner's Necromancer tree edit of 2026-12-21,
	// as Lit Fuse leaves it out; until then its landing detonated them too.
	if (Slot != ECataclysmAbilitySlot::BasicAttack)
	{
		UCataclysmRemains::DetonateWhere(Self, IsInside, DetonationsStruck.Get());
	}
	DetonatedAt.Reset();
	if (!Self)
	{
		MinionsDetonated = 0;
		return 0;
	}

	// EVERY WEAPON SKILL'S LANDING ARRIVES HERE, since the finishing of the Death Cataclysm (2026-11-26): the call sites
	// no longer ask the row's `Detonates` key, so what a skill's area holds can be detonated whatever its row says. The
	// caster's MINIONS are detonated only below, by the row's key or Lit Fuse (`DetonatesOwnMinions`); a skill with
	// neither leaves them standing.
	if (!DetonatesOwnMinions())
	{
		MinionsDetonated = 0;
		return 0;
	}

	// WHO THE CASTER COMMANDS, AND NOT WHICH SIDE IS FRIENDLY. "Every minion of yours" is a question about whose it is,
	// which `UCataclysmCommand::ThingsCommandedBy` answers by walking the level (the living only); a side would leave
	// out a minion of the caster's that Madness has turned, and would need the caster to have a team at all.
	//
	// GATHERED FIRST AND EXPLODED AFTER. An explosion strikes enemies, and a kill it makes may raise or destroy things
	// in its turn; the list is settled before the first one goes off, and each is asked again as it comes up.
	TArray<TWeakObjectPtr<ACataclysmMinion>> Caught;
	TArray<FVector> StoodAt;
	int32 Held = 0;
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Self))
	{
		ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower);
		if (Minion && Minion->Summoner.Get() == Self && !Minion->bIsMachine)
		{
			++Held;
			if (Minion != StartedFrom && IsInside(*Minion))
			{
				Caught.Add(Minion);
				StoodAt.Add(Minion->GetActorLocation());
			}
		}
	}

	// AND THE CASTER IS TOLD EACH ONE WENT, AS IT IS TOLD OF A MINION KILLED (`NoteMinionDied`): Marrow Feast, "When one
	// of your minions dies or is detonated" (the Death skills merge, 2026-11-26). A JUDGEMENT: a detonation is one way a
	// minion dies, as the Necromancer's "dies without being detonated" nodes read it, so the clocks Death Ward and Bone
	// Knit ask start too. Told before the blast, while the body still stands, as a killed minion is. NOT the Fervour or
	// the shield a minion killed grants (`UCataclysmFervour::GainOnMinionDeath`): those pay for a loss, and a minion
	// spent on purpose is not one. `UCataclysmDetonation::Detonate` tells it, since slice C.
	int32 Exploded = 0;
	for (int32 Index = 0; Index < Caught.Num(); ++Index)
	{
		ACataclysmMinion* Minion = Caught[Index].Get();
		if (!IsValid(Minion))
		{
			// AN EARLIER ONE'S BLAST SET IT OFF FIRST, Mass Grave's ring: detonated all the same.
			DetonatedAt.Add(StoodAt[Index]);
			continue;
		}
		if (!UCataclysmSkillEffects::IsDead(Minion))
		{
			// AS THIS SKILL'S AREA HIT, since 2026-11-26: 200% of the caster's weapon damage (`ExplodeSetOffBy`). THROUGH
			// `UCataclysmDetonation::Detonate` since the finishing of the Death Cataclysm, slice C, which tells the caster
			// first (`NoteMinionDied`, as this did) and pays what the Charnel limb adds to a detonation.
			if (UCataclysmDetonation::Detonate(Minion, this))
			{
				++Exploded;
				DetonatedAt.Add(StoodAt[Index]);
			}
		}
	}

	MinionsDetonated = Exploded;
	// SAID EVERY TIME, NOUGHT INCLUDED, at Display since 2026-11-26: the owner's play-test could not tell from the log
	// whether Open Grave's landing had reached any of the husks.
	UE_LOG(LogCataclysm, Display, TEXT("%s exploded %d of its caster's %d minion%s within its reach."), *SkillName,
		   Exploded, Held, Held == 1 ? TEXT("") : TEXT("s"));
	return Exploded;
}

int32 UCataclysmSkillTemplate::DetonateOwnMinionsAround(const FVector& Centre, float RadiusCm)
{
	// THE BODY COUNTS, AS IT DOES FOR AN ENEMY: `FindEnemiesInSphere` overlaps the sphere with a body's capsule, so a
	// minion is inside when its centre is within the radius and its own body's. Measured along the ground, as the cone
	// and the line are, so a minion on a step is not left out.
	if (RadiusCm <= 0.0f)
	{
		return 0;
	}
	return DetonateOwnMinionsWhere([&Centre, RadiusCm](const AActor& Minion)
	{
		const float Reach = RadiusCm + UCataclysmTargeting::BodyRadiusOf(&Minion);
		return FVector::DistSquared2D(Minion.GetActorLocation(), Centre) <= Reach * Reach;
	}, StartsFrom.Body.Get());
}

int32 UCataclysmSkillTemplate::DetonateOwnMinionsAlong(const FVector& Start, const FVector& End, float HalfWidthCm)
{
	return DetonateOwnMinionsAlongPath({Start, End}, HalfWidthCm, StartsFrom.Body.Get());
}

int32 UCataclysmSkillTemplate::DetonateOwnMinionsAlongPath(const TArray<FVector>& Path, float HalfWidthCm,
														   const AActor* StartedFrom)
{
	// EACH BODY MEASURED AT ITS CENTRE, as `UCataclysmTargeting::FindEnemiesInLine` measures an enemy.
	if (HalfWidthCm <= 0.0f)
	{
		return 0;
	}
	return DetonateOwnMinionsWhere([&Path, HalfWidthCm](const AActor& Minion)
	{
		for (int32 Index = 1; Index < Path.Num(); ++Index)
		{
			if (UCataclysmTargeting::IsInLine(Path[Index - 1], Path[Index], Minion.GetActorLocation(), HalfWidthCm))
			{
				return true;
			}
		}
		return false;
	}, StartedFrom);
}

int32 UCataclysmSkillTemplate::OrderEveryCommandedStrikeOn(AActor* Target)
{
	return OrderEveryCommandedStrikeAmong({Target});
}

int32 UCataclysmSkillTemplate::OrderEveryCommandedStrikeAmong(const TArray<AActor*>& Targets)
{
	CommandedStrikes = 0;
	AActor* Self = Avatar();
	if (!Self || !Targets.ContainsByPredicate([](const AActor* One) { return IsValid(One); }))
	{
		return 0;
	}

	// WHOSE TURN IT IS TO BE STRUCK. One order goes to each in turn, and an enemy that has died is passed over while another
	// is left to try. With one enemy, which is every order but that of Compel's arcs, it is always that one.
	int32 Turn = 0;
	const auto NextToStrike = [&Targets, &Turn]()
	{
		AActor* Next = Targets[Turn++ % Targets.Num()];
		for (int32 Tried = 1; Tried < Targets.Num() && (!IsValid(Next) || UCataclysmSkillEffects::IsDead(Next)); ++Tried)
		{
			Next = Targets[Turn++ % Targets.Num()];
		}
		return Next;
	};

	// "WHEREVER IT HAPPENS TO BE STANDING" IS THE HALF THAT NEEDED SAYING, and it is why nothing here checks a
	// distance. A creature ordered onto an enemy across the room strikes it from where it is; the row is explicit
	// that reaching it is not the player's problem. That is what makes Compel worth a Heavy slot rather than being a
	// slower Quarry. (Compel's own words, moved here from `UCataclysmProjectileSkill::Land` on 2026-11-24.)
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Self))
	{
		if (ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(Follower))
		{
			// A STUNNED, KNOCKED-DOWN OR FEARED CREATURE IS NOT ORDERED, ruled 2026-10-27 (#2560), as the echo
			// strike asks since #2558: `CannotAct`, then the flee step, in the brain's order. Skipped before the
			// order, so it is neither ordered nor counted, and `CommandedStrikes` still means "ordered".
			// NOR IS A SUMMON THAT IS STILL RISING (`ACataclysmMinion::SecondsToRise`, 2026-12-23).
			const AActor* Striker = Body;
			const ACataclysmMinion* const Summoned = Cast<ACataclysmMinion>(Striker);
			FVector FleeSource;
			if (UCataclysmSkillEffects::CannotAct(Striker) || UCataclysmFear::FleeSourceOf(Striker, FleeSource)
				|| (Summoned && Summoned->IsStillRising()))
			{
				continue;
			}
			// `AttackTarget` IS WHAT A BRAIN CALLS WHEN IT DECIDES TO SWING, so ordering one is the same act the
			// creature would have taken itself. A minion swings; a subjugated enemy uses its own attack, which is
			// what "keeps its own abilities" means for a thrall; the base class does nothing at all.
			//
			// A THRALL STRIKES AS A RULE ORDERS IT, issue #783: its blow waits for its swing and is not measured
			// against reach when it lands, which is "wherever it happens to be standing" kept true.
			//
			// AND THE PLAYER SEES WHICH CREATURE STRUCK, from across the room too, WHEN ITS BLOW LANDS and not when it is ordered:
			// "your creatures' blows land there with the same fire" (ruled by the coordinating session 2026-12-23).
			AActor* const Target = NextToStrike();
			const TGuardValue<TWeakObjectPtr<const UCataclysmSkillTemplate>> Obeys(Body->StrikesByOrderOf,
																				  TWeakObjectPtr<const UCataclysmSkillTemplate>(this));
			if (ACataclysmEnemyCharacter* Thrall = Cast<ACataclysmEnemyCharacter>(Body))
			{
				Thrall->StrikeAsARuleOrders(Target);
			}
			else
			{
				Body->AttackTarget(Target);
			}
			++CommandedStrikes;
		}
	}

	if (CommandedStrikes > 0)
	{
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' ordered %d commanded creatures onto %d enemies."), *SkillName,
			   CommandedStrikes, Targets.Num());
	}
	return CommandedStrikes;
}

// ==========================================================================
// Consuming burn -- the Sword's verb
// ==========================================================================

TArray<AActor*> UCataclysmSkillTemplate::ConsumeBurnFrom(
	const TArray<AActor*>& Targets)
{
	TArray<AActor*> Consumed;
	FiresTakenForTheBlow.Reset();
	if (!Params.bConsumeBurn || Targets.IsEmpty())
	{
		return Consumed;
	}

	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	if (!Burn.IsValid())
	{
		return Consumed;
	}

	for (AActor* Target : Targets)
	{
		if (!UCataclysmSkillEffects::HasTag(Target, Burn))
		{
			continue;
		}

		// REMOVED BY TAG, WHICH TAKES THE WHOLE BURN AND NOT A SHARE OF IT.
		// `RemoveEffectsGranting` says in its own header that two casters
		// granting one tag share one effect, so consuming it takes it from both.
		// That is the right answer for this: the design's word is "consumed",
		// and a fire that is partly put out is not a mechanic anything states.
		if (UCataclysmSkillEffects::RemoveEffectsGranting(Target, Burn) > 0)
		{
			Consumed.Add(Target);
			FiresTakenForTheBlow.Add(Target);
		}
	}

	if (!Consumed.IsEmpty())
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' consumed the burn from %d of %d targets."),
			*SkillName, Consumed.Num(), Targets.Num());
	}
	DrawTheFireTaken(Consumed, CataclysmSkillVisualRows::StruckAtOnce);

	return Consumed;
}

bool UCataclysmSkillTemplate::SpendAFireTakenFrom(const AActor* Target) const
{
	return Target && FiresTakenForTheBlow.RemoveSingle(Target) > 0;
}

bool UCataclysmSkillTemplate::BurstsAreItsHits() const
{
	return Params.bConsumeBurn && Params.ConsumeRadiusCm > 0.0f;
}

TArray<AActor*> UCataclysmSkillTemplate::EnemiesTheBurstReaches(const AActor* BurstFrom) const
{
	TArray<AActor*> Reached;
	AActor* Self = Avatar();
	if (!Self || !IsValid(BurstFrom))
	{
		return Reached;
	}

	// A CONE IN PLACE OF THE CIRCLE, for a row of `ConsumeSpreadConeMetresStat` (Touch Off's skill enchantment,
	// DEM-SW-S-6): the burst is thrown away from where the use was cast, and its damage and its fire follow the cone.
	if (BurstIsACone())
	{
		return EnemiesTheConeReaches(BurstFrom);
	}

	const float ReachCm = Params.ConsumeRadiusCm * AreaOfEffectMultiplier();
	if (ReachCm <= 0.0f)
	{
		return Reached;
	}

	// THE ENEMY AT THE BURST'S CENTRE IS IN IT, FIRST. Its fire is what burst. The sphere search would find it too; it
	// is put first and the search's copy dropped, so the order does not depend on how the search measures a body.
	Reached.Add(const_cast<AActor*>(BurstFrom));
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, BurstFrom->GetActorLocation(),
																  ReachCm))
	{
		Reached.AddUnique(Caught);
	}
	return Reached;
}

TArray<AActor*> UCataclysmSkillTemplate::EnemiesTheBurstsStrike(const TArray<AActor*>& Consumed) const
{
	TArray<AActor*> Blows;
	const bool bShotgun = CanShotgun();
	for (const AActor* One : Consumed)
	{
		for (AActor* Caught : EnemiesTheBurstReaches(One))
		{
			// ONE BURST AN ENEMY A USE, the multi-instance rule (ruled 2026-12-19), UNLESS THE SKILL CAN SHOTGUN: then
			// each burst that reaches an enemy strikes it.
			if (bShotgun || !Blows.Contains(Caught))
			{
				Blows.Add(Caught);
			}
		}
	}
	return Blows;
}

int32 UCataclysmSkillTemplate::IgniteAroundConsumed(
	const TArray<AActor*>& Consumed)
{
	if (Consumed.IsEmpty())
	{
		return 0;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	// WHAT A HELD BUFF SPREADS, AND ONLY THAT, SINCE 2026-12-19. Ashen Edge grants
	// four metres while it runs and consumes nothing itself. Touch Off's own three
	// metres are its bursts (`BurstsAreItsHits`), which set alight through its
	// burn rider, so they are not added here: the header says why. A caster with
	// no such buff spreads nothing here, whatever skill consumed.
	const float RadiusCm = HeldConsumeSpreadRadiusCm(Self) * AreaOfEffectMultiplier();
	if (RadiusCm <= 0.0f)
	{
		return 0;
	}

	// WHAT THE SPREAD BURN IS WORTH, AND SINCE 2026-08-24 THE ANSWER IS THE SAME
	// WHATEVER THIS COMPUTES. Burn is a flat 25 a second, so the figure below
	// reaches `DamagePerTickAgainst`, which reads the percent-of-hit column, and
	// that column is zero for Burn. Nothing about the spread's strength depends
	// on it.
	//
	// IT IS COMPUTED ANYWAY, AND KEPT, for two reasons. `ApplyBurn` still takes
	// a hit figure and would refuse an incidental burn without one, and a future
	// ailment stating a percent of the hit would need exactly this number. The
	// skill's own blow is the right one: it is what the fire being spent was
	// worth.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Self);
	const float HitDamage = UCataclysmSkillEffects::ModifiedDamage(
		AbilitySystem,
		UCataclysmSkillEffects::WeaponDamageOf(AbilitySystem)
			* GetDamagePercent() / 100.0f,
		SkillTags);
	if (HitDamage <= 0.0f)
	{
		return 0;
	}
	return SetAlightAround(Consumed, RadiusCm, HitDamage);
}

int32 UCataclysmSkillTemplate::SetAlightAround(const TArray<AActor*>& Consumed, float RadiusCm, float HitDamage)
{
	AActor* Self = Avatar();
	if (!Self || RadiusCm <= 0.0f)
	{
		return 0;
	}

	int32 Lit = 0;
	TArray<const AActor*> SeenReached;
	for (AActor* One : Consumed)
	{
		if (!IsValid(One))
		{
			continue;
		}

		for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(
				GetWorld(), Self, One->GetActorLocation(), RadiusCm))
		{
			// NOT THE ENEMY WHOSE FIRE THIS WAS. Relighting it from its own
			// spread would make consuming it free, and every consuming skill
			// would leave the field exactly as it found it.
			if (Consumed.Contains(Caught))
			{
				continue;
			}

			// A DESIGNED BURN, because spreading fire is the whole of what this
			// function is for: the Sword's Flashpoint says "set alight
			// everything the burst catches" and it is the row's own sentence
			// rather than a chance on hit.
			if (UCataclysmSkillEffects::ApplyBurn(Self, Caught, HitDamage,
												  /*bScalesWithInstigator=*/true,
												  /*bBurnIsDesigned=*/true,
												  /*DealtBy=*/nullptr, /*Skill=*/this))
			{
				++Lit;
				// ONE LINE TO EACH, from the first fire that reached it, and as many as a blow shows at once.
				if (SeenReached.Num() < CataclysmSkillVisualRows::StruckAtOnce && !SeenReached.Contains(Caught))
				{
					SeenReached.Add(Caught);
					DrawFireLeaping(One->GetActorLocation(), *Caught);
				}
			}
		}
	}

	if (Lit > 0)
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' spread fire from %d consumed enemies to %d others, "
				 "within %.0fcm."),
			*SkillName, Consumed.Num(), Lit, RadiusCm);
	}

	return Lit;
}

// ==========================================================================
// Touch Off throws its bursts away from you: DEM-SW-S-6
// ==========================================================================

const TCHAR* UCataclysmSkillTemplate::ConsumeSpreadConeMetresStat = TEXT("consume_spread_cone_metres");

float UCataclysmSkillTemplate::ConsumeSpreadConeCmWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Touch Off's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ConsumeSpreadConeMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

bool UCataclysmSkillTemplate::BurstIsACone() const
{
	return ConsumeSpreadConeCmWithRows() > 0.0f;
}

TArray<AActor*> UCataclysmSkillTemplate::EnemiesTheConeReaches(const AActor* BurstFrom) const
{
	const AActor* Self = Avatar();
	const UWorld* World = GetWorld();
	// THE ROW'S METRES AND THE AREA MULTIPLIER, AND NOTHING ELSE: Ashen Edge's held spread is its own circle and is never
	// added to a burst (ruled 2026-12-19).
	const float LengthCm = ConsumeSpreadConeCmWithRows() * AreaOfEffectMultiplier();
	if (!Self || !World || !IsValid(BurstFrom) || LengthCm <= 0.0f)
	{
		return TArray<AActor*>();
	}

	// "POINTING AWAY FROM YOU": from where the use is cast to the burst, along the floor. A burst on the cast origin has
	// no such direction, and its cone points along the user's facing, a judgement.
	const FVector At = BurstFrom->GetActorLocation();
	FVector Away = At - CastOrigin();
	Away.Z = 0.0f;
	if (!Away.Normalize())
	{
		Away = Self->GetActorForwardVector().GetSafeNormal2D();
	}
	TArray<AActor*> Reached = UCataclysmTargeting::FindEnemiesInCone(World, Self, At, Away, LengthCm, ConsumeSpreadConeDegrees);
	// LIVING ONES: a corpse has no fire to catch and takes no hit.
	Reached.RemoveAll([](const AActor* One) { return UCataclysmSkillEffects::IsDead(One); });
	return Reached;
}

int32 UCataclysmSkillTemplate::SpreadFireAround(AActor* From)
{
	if (Params.SpreadWhen.IsEmpty() || Params.SpreadRadiusCm <= 0.0f
		|| !IsValid(From))
	{
		// The ordinary case: one row in the sheet states this.
		return 0;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	// ONE CONDITION IS DEFINED AND IT IS THE ONE THE ROW STATES. `Burning` is
	// all Hex of Cinders asks for. A cell naming anything else spreads nothing
	// and says so, rather than spreading from every target as though the
	// condition had been met -- which is the failure mode that made
	// `MovementMode` and `OnDeath` silently run the wrong branch before.
	if (!Params.SpreadWhen.Equals(TEXT("Burning"), ESearchCase::IgnoreCase))
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' states SpreadWhen='%s', which is not a condition this "
				 "build knows. No fire was spread."),
			*SkillName, *Params.SpreadWhen);
		return 0;
	}

	// READ OFF THE TARGET'S OWN TAGS, so any source of burn counts and not only
	// this character's. That is the same reading the doubled curse duration
	// beside it takes for Whisper of Madness.
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	if (!Burn.IsValid() || !UCataclysmSkillEffects::HasTag(From, Burn))
	{
		// A hex laid on an enemy that is not burning is a working cast that
		// spreads nothing. The condition is on the target, not on the cast.
		return 0;
	}

	// WHAT THE SPREAD BURN IS WORTH, and since burn went flat on 2026-08-24 the
	// answer does not depend on this figure at all -- `DamagePerTickAgainst`
	// reads the percent-of-hit column and that column is zero for Burn. It is
	// computed for the reason the consuming spread above computes one: a future
	// ailment stating a percent of the hit would need it.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Self);
	const float HitDamage = UCataclysmSkillEffects::ModifiedDamage(
		AbilitySystem,
		UCataclysmSkillEffects::WeaponDamageOf(AbilitySystem)
			* GetDamagePercent() / 100.0f,
		SkillTags);

	int32 Lit = 0;
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, From->GetActorLocation(), Params.SpreadRadiusCm * AreaOfEffectMultiplier()))
	{
		// NOT THE ENEMY THE FIRE CAME FROM. It is already alight -- that is the
		// condition this whole function tested -- so relighting it would only
		// refresh a burn the row never said it refreshes.
		if (Caught == From)
		{
			continue;
		}

		// A DESIGNED BURN, because spreading fire is the row's own sentence.
		// Issue #917: Hex of Cinders is a Support-slot skill dealing no damage,
		// so without that decision this would light nobody at all.
		if (UCataclysmSkillEffects::ApplyBurn(Self, Caught, HitDamage,
											  /*bScalesWithInstigator=*/true,
											  /*bBurnIsDesigned=*/true,
											  /*DealtBy=*/nullptr, /*Skill=*/this))
		{
			if (++Lit <= CataclysmSkillVisualRows::StruckAtOnce)
			{
				DrawFireLeaping(From->GetActorLocation(), *Caught);
			}
		}
	}

	if (Lit > 0)
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' spread fire from a burning target to %d others, within "
				 "%.0fcm."),
			*SkillName, Lit, Params.SpreadRadiusCm * AreaOfEffectMultiplier());
	}

	return Lit;
}

float UCataclysmSkillTemplate::HeldConsumeSpreadRadiusCm(const AActor* Self)
{
	// ASKED OF THE CASTER'S RUNNING ABILITIES RATHER THAN HELD AS STATE. Ashen
	// Edge is a self buff that lasts ten seconds, and while it lasts it IS an
	// active ability on the caster, so the radius it grants can be read from it
	// directly. Recording it somewhere else would be a second copy that has to
	// be cleared when the buff ends, cancels, or its owner dies.
	//
	// THE LARGEST RATHER THAN THE SUM, because two copies of one buff are one
	// buff: the design gives every player-applied effect a single stack, and a
	// second application refreshes rather than adds.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Self);
	if (!AbilitySystem)
	{
		return 0.0f;
	}

	float Largest = 0.0f;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		const UCataclysmSkillTemplate* Running =
			Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());

		// A SELF BUFF AND NOT ANY RUNNING SKILL. A skill that consumes states a
		// ConsumeRadius of its own for its own spread, and reading it here as
		// well would double it for the skill that is running.
		if (Running && Running->Shape() == ECataclysmSkillShape::SelfBuff)
		{
			Largest = FMath::Max(Largest, Running->Params.ConsumeRadiusCm);
		}
	}
	return Largest;
}

float UCataclysmSkillTemplate::HeldRangeIncreasePercent(const AActor* Self)
{
	// THE SAME SHAPE AS `HeldConsumeSpreadRadiusCm` DIRECTLY ABOVE, for the same
	// reasons its comments give: a lasting buff is an active ability while it
	// lasts, so its own numbers are the answer and nothing has to be cleared.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Self);
	if (!AbilitySystem)
	{
		return 0.0f;
	}

	float Largest = 0.0f;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		const UCataclysmSkillTemplate* Running =
			Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (Running && Running->Shape() == ECataclysmSkillShape::SelfBuff)
		{
			Largest = FMath::Max(Largest, Running->Params.RangeIncrease);
		}
	}
	return Largest;
}

float UCataclysmSkillTemplate::HeldMeleeReachCm(const AActor* Self)
{
	// THE SAME SHAPE AS `HeldRangeIncreasePercent` DIRECTLY ABOVE. Issue #2885, the Death draft's N21, slice DS4: the
	// Spear's Grim Reach. A lasting buff is an active ability while it lasts, so its own number is the answer and
	// nothing is left behind when it ends, is cancelled, or its holder dies.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Self);
	if (!AbilitySystem)
	{
		return 0.0f;
	}

	float Largest = 0.0f;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		const UCataclysmSkillTemplate* Running =
			Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (Running && Running->Shape() == ECataclysmSkillShape::SelfBuff)
		{
			Largest = FMath::Max(Largest, Running->Params.MeleeReachCm);
		}
	}
	return Largest;
}

// ==========================================================================
// A skill's own damage scaling
// ==========================================================================

float UCataclysmSkillTemplate::ScalingUnits(int32 ConsumedCount,
										   bool bThisTargetConsumed) const
{
	// EVERY SOURCE LISTED, their units added (issue #3098). A skill's own row names one; a player's row may add more.
	float Units = 0.0f;
	for (const FString& Source : UCataclysmShapeParamRows::ListWords(Params.ScalingSource))
	{
		Units += UnitsFromOneSource(Source, ConsumedCount, bThisTargetConsumed);
	}
	return Units;
}

float UCataclysmSkillTemplate::UnitsFromOneSource(const FString& Source, int32 ConsumedCount,
												 bool bThisTargetConsumed) const
{
	if (Source.Equals(TEXT("HealthMissing"), ESearchCase::IgnoreCase))
	{
		const UAbilitySystemComponent* AbilitySystem =
			UCataclysmTargeting::AbilitySystemOf(Avatar());
		if (!AbilitySystem)
		{
			return 0.0f;
		}

		const float Counted = UCataclysmHealthDebt::HealthCountedPercent(AbilitySystem);

		// PERCENTAGE POINTS MISSING, because the row is written per point:
		// "1% increased damage for every 1% of your maximum health you are
		// currently missing". A character at half health is 50 units, not 0.5.
		// Below nought is a character with no maximum health, which misses none.
		return Counted < 0.0f ? 0.0f : 100.0f - Counted;
	}

	if (Source.Equals(TEXT("Meter"), ESearchCase::IgnoreCase))
	{
		// HOW FAR A LASTING CHARGE HAS ALREADY WALKED. The Greatsword's
		// Inexorable: "the further you walked, the harder it hits", written as
		// `MoreDamagePer=3; ScalingSource=Meter`.
		//
		// A CAST RATHER THAN A VIRTUAL, BECAUSE THIS IS THE ONE SOURCE THAT
		// BELONGS TO ONE SHAPE. Every other source here is a question any skill
		// could ask, and no shape but Movement has a distance to report. A row
		// naming `Meter` on any other shape answers zero, which is the same
		// answer every uncounted source already gives.
		if (const UCataclysmMovementSkill* Walk =
				Cast<const UCataclysmMovementSkill>(this))
		{
			// METRES, because the row is written per metre and the engine keeps
			// centimetres.
			return Walk->WalkedCm / 100.0f;
		}

		return 0.0f;
	}

	if (Source.Equals(TEXT("Second"), ESearchCase::IgnoreCase))
	{
		// HOW LONG A PLANTED WEAPON HAS STOOD IN THE GROUND. The Greatsword's
		// Buried Fire: "erupt for damage that rises with how long you left it",
		// written as `MoreDamagePer=12; ScalingSource=Second`.
		//
		// ASKED OF THE SWORD RATHER THAN OF THE SKILL, unlike `Meter` above,
		// which asks the movement skill that did the walking. The sword is the
		// thing that has been standing there and it is what counts the seconds,
		// so the eruption and the fire around it cannot disagree about how long
		// it has been.
		//
		// `UCataclysmSelfBuffSkill` NAMES THE SAME SOURCE AND NEVER REACHES HERE.
		// The Famine Sword's Blood Hunger counts the seconds it has lasted, and
		// the buff has its own count, `SecondsHeld`. Two different
		// things are being counted and each is counted by whatever did it.
		if (const ACataclysmPlantedWeapon* Sword =
				ACataclysmPlantedWeapon::HeldBy(Avatar()))
		{
			return Sword->SecondsPlanted();
		}

		return 0.0f;
	}

	if (Source.Equals(TEXT("Consumed"), ESearchCase::IgnoreCase))
	{
		// EVERY OTHER ENEMY, so one fire put out is worth nothing. Extinction:
		// "rising by 15% for every OTHER enemy consumed in the same instant".
		return static_cast<float>(FMath::Max(0, ConsumedCount - 1));
	}

	if (Source.Equals(TEXT("Consume"), ESearchCase::IgnoreCase))
	{
		// ONE OR NOTHING, ASKED OF THE ENEMY IN FRONT. Quench: "any enemy
		// already alight has their fire consumed and takes 50% more damage for
		// it", so an enemy that was never alight takes the plain blow.
		return bThisTargetConsumed ? 1.0f : 0.0f;
	}

	if (Source.Equals(TEXT("HitTaken"), ESearchCase::IgnoreCase))
	{
		// HOW MANY BLOWS LANDED ON THE CASTER WHILE THE SWING WAS DRAWN BACK.
		// The Greatsword's The Whole Weight: "every hit you take during the
		// wind-up adds 8% more damage to what follows", written as
		// `MoreDamagePer=8; ScalingSource=HitTaken`. Issue #1141.
		//
		// AND HOW MANY LANDED ON THE HOLDER WHILE THE AURA WAS UP. The Fist's
		// Living Pyre: "every hit you take raises the pyre's fire damage by 8%
		// with no cap", the same two keys on a different shape. Issue #1162.
		//
		// TWO SHAPES ASKED IN TURN RATHER THAN A VIRTUAL, which is what `Meter`
		// and `Second` above already do for one shape each. Each of the two
		// counts its own window: a Strike counts blows during a wind-up, an aura
		// counts blows while the ring burns, and neither could answer for the
		// other. A row naming `HitTaken` on any of the other six shapes answers
		// zero, which is the same answer every uncounted source already gives.
		//
		// `UCataclysmSelfBuffSkill` COUNTS BLOWS TAKEN AS WELL AND NEVER REACHES
		// HERE, the same way it does for `Second`. The Greataxe's Burning Wrath
		// reacts to being struck while it lasts, and a buff has its own `Units`.
		// Three different things are counted and each is counted by whatever it
		// happened to.
		if (const UCataclysmStrikeSkill* Held =
				Cast<const UCataclysmStrikeSkill>(this))
		{
			return static_cast<float>(Held->BlowsTakenWhileHolding);
		}

		if (const UCataclysmAuraSkill* Ring =
				Cast<const UCataclysmAuraSkill>(this))
		{
			return static_cast<float>(Ring->BlowsTaken);
		}

		return 0.0f;
	}

	if (Source.Equals(TEXT("Fervour"), ESearchCase::IgnoreCase))
	{
		// THE FERVOUR HELD AS THE BLOW LANDS. Issue #2885, the Death draft's N7, slice DS3: the Greataxe's Grim Swath,
		// "208% weapon damage, 1% more for every 2 Fervour you hold, to at most 364%", written as `MoreDamagePer=0.5;
		// ScalingSource=Fervour; MaxDamagePercent=364` (200% and 350% until the per-skill damage ruling of 2026-12-03). Every point held is a unit, so 100 held is 50% more. Read here,
		// at the blow, after the use's own Fervour cost was paid (`CommitAndBegin`), which is "what you hold" when it
		// lands; the draft's judgement that it reads before Soul Fuel spends is about a node not built.
		return FervourHeldBy(Avatar());
	}

	if (Source.Equals(TEXT("FervourSpent"), ESearchCase::IgnoreCase))
	{
		// THE FERVOUR THIS USE SPENT, ITS COST AMONG IT. Issue #2885, the Death draft's N13, slice DS4: the Wand's
		// Requiem, "spend every Fervour you hold, the Ultimate's 50 among it ... 400% weapon damage, 1% more for every
		// Fervour spent, to at most 1,100%", written as `SpendsAllFervour=1; MoreDamagePer=1; ScalingSource=FervourSpent;
		// MaxDamagePercent=1100`. Spent when the use was paid for (`UCataclysmStrikeSkill::ActivateAbility`), so the pool
		// is empty by the time the blow lands and only this remembers it.
		return FervourSpentThisUse;
	}

	// One of the sources nothing counts here -- Kill, Bounce, Pierced, Pinned --
	// (a flying shot counts Bounce and, since 2026-12-21, Pierced for itself)
	// or Burning, Kill, Pinned and a buff's own Second, which
	// `UCataclysmSelfBuffSkill::Units` counts for itself. Scaling by nothing is
	// the safe answer: a skill naming one deals its plain damage rather than a
	// figure taken from the wrong thing.
	return 0.0f;
}

float UCataclysmSkillTemplate::ScaledDamagePercent(float Units) const
{
	float Percent = GetDamagePercent();

	if (Units > 0.0f)
	{
		// THE TWO BUCKETS, APPLIED THE WAY THE DESIGN DEFINES THEM. Increases
		// are summed and applied once; a More multiplies on its own. A skill
		// stating both is therefore not the same as one stating their total,
		// which is why `docs/DECISIONS.md` puts the bucket in the parameter's
		// name rather than in a column beside it.
		Percent *= 1.0f + Params.IncreasedDamagePer * Units / 100.0f;
		Percent *= 1.0f + Params.MoreDamagePer * Units / 100.0f;
	}

	if (Params.MaxDamagePercent > 0.0f)
	{
		Percent = FMath::Min(Percent, Params.MaxDamagePercent);
	}

	return Percent;
}

float UCataclysmSkillTemplate::HitScaled(const TArray<AActor*>& Targets,
										const TArray<AActor*>& Consumed)
{
	if (Targets.IsEmpty())
	{
		return 0.0f;
	}

	// ONE ATTACK, HOWEVER MANY CALLS DEAL IT. Issue #1515. A Consume split below
	// deals one swing in two `HitTargets` calls, and both must carry the swing's
	// count and share one payment, so the attack begins here for the whole
	// group rather than once in each call. Every shape that reaches this --
	// a Strike's swing, a Charge's landing, a Flicker arrival, an Advance step
	// -- is therefore counted the same way.
	//
	// UNLESS A ROW PUTS EVERY FIRE CONSUMED INTO ONE ENEMY (Extinction, DEM-SW-U-5, 2026-12-18): for a skill that prices
	// the whole use alike (not `Consume`, which prices each target) and a use that consumed at least one burn, the
	// attack is that one enemy alone, decided here before it begins so it counts one enemy struck. See
	// `ConsumedIntoOneEnemyStat`.
	const bool bPricedPerTarget = UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Consume"));
	AActor* const Alone = !bPricedPerTarget && !Consumed.IsEmpty() && PutsConsumedIntoOneEnemy()
		? ConsumedEnemyToHitAlone(Consumed)
		: nullptr;
	TArray<AActor*> JustTheOne;
	if (Alone)
	{
		JustTheOne.Add(Alone);
	}
	const bool bBeganForTheWholeGroup = BeginAttackOn(Alone ? JustTheOne : Targets);
	ON_SCOPE_EXIT
	{
		if (bBeganForTheWholeGroup)
		{
			EndAttack();
		}
	};

	// ONE HIT OF THE SUM: the figure each target of the use would have taken, which is one figure for the whole use,
	// times the number consumed. Its burn follows the hit (`HitEveryTarget`), so only it is set alight again.
	if (Alone)
	{
		++ConsumedIntoOneHits;
		ConsumedIntoOneLastTarget = Alone;
		const float EachWouldHaveTaken = PercentHitScaledGivesAnAlly(Consumed);
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' put %d fires into %s, at %.0f%% each."), *SkillName, Consumed.Num(),
			   *GetNameSafe(Alone), EachWouldHaveTaken);
		return HitTargets(JustTheOne, EachWouldHaveTaken * Consumed.Num());
	}

	// NOTHING TO SCALE BY, so this is the ordinary blow. Every skill that states
	// no ScalingSource takes this path, which is 50 of the 56 Demonic rows.
	if (Params.ScalingSource.IsEmpty()
		|| (Params.IncreasedDamagePer <= 0.0f && Params.MoreDamagePer <= 0.0f))
	{
		return HitTargets(Targets, ScaledDamagePercent(0.0f));
	}

	// PER TARGET OR PER USE, and only `Consume` is per target. Splitting the
	// group for a source that is not would deal two identical blows in two
	// calls, which changes nothing but costs a second pass over the targets.
	if (!UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Consume")))
	{
		return HitTargets(Targets,
						  ScaledDamagePercent(ScalingUnits(Consumed.Num(), false)));
	}

	TArray<AActor*> Burned;
	TArray<AActor*> Untouched;
	for (AActor* Target : Targets)
	{
		(Consumed.Contains(Target) ? Burned : Untouched).Add(Target);
	}

	float Total = 0.0f;
	if (!Burned.IsEmpty())
	{
		Total += HitTargets(
			Burned, ScaledDamagePercent(ScalingUnits(Consumed.Num(), true)));
	}
	if (!Untouched.IsEmpty())
	{
		Total += HitTargets(
			Untouched, ScaledDamagePercent(ScalingUnits(Consumed.Num(), false)));
	}
	return Total;
}

bool UCataclysmSkillTemplate::BeginAttackOn(const TArray<AActor*>& Targets)
{
	// AN ATTACK ALREADY IN PROGRESS OWNS THE COUNT, which is how both halves of a
	// Consume split carry the whole swing's.
	if (AttackEnemiesStruckTogether >= 0)
	{
		return false;
	}

	AttackEnemiesStruckTogether = Targets.Num();

	// WHETHER THIS ATTACK BEGAN AT A FULL FERVOUR POOL, TAKEN BEFORE ANYTHING BELOW SPENDS IT: the Berserker's "when you
	// attack at maximum Fervour", read by `attack_at_full_fervour` on this attack's blows and kills until `EndAttack`.
	// And the event of the same name, for a row granting a stack on it (War Cry, Rapid Fire). The War trees' slice E1
	// (2026-11-27). Berserking empties the pool on this same attack, so a check after it would never hold.
	if (UCataclysmAbilitySystemComponent* Attacking =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		const bool bPoolFull = Attacking->IsClassResourceFull();
		// OR IT IS ONE OF THE ATTACKS UNSTOPPABLE COUNTS AS SUCH, the owner's Berserker tree edit of 2026-12-21: "your
		// next attacks also count as attacks at maximum Fervour". Taken only by an attack that struck somebody and only
		// when the pool is not full by itself, so an attack at a full pool never uses one up.
		const bool bStruckSomebody = Targets.Num() > 0;
		const bool bFull = bPoolFull || (bStruckSomebody && Attacking->TakeAttackCountedAtFullFervour(SkillTags));
		Attacking->SetAttackBeganAtFullFervour(bFull);
		// AND THE ATTACK'S FIRST LANDED BLOW IS STILL TO COME, for `first_hit_of_an_attack` (Seismic Slam, 2026-12-18).
		Attacking->SetAttacksFirstHitPending(true);
		if (bFull)
		{
			Attacking->ActOnEvent(FName(TEXT("attack_at_full_fervour")), &SkillTags);
		}
		// AND ONLY A POOL THAT WAS REALLY FULL GRANTS MORE OF THEM: "Attacks counted this way do not add more", or the
		// first would keep every attack after it at maximum Fervour for ever.
		if (bPoolFull && bStruckSomebody)
		{
			Attacking->GrantAttacksCountedAtFullFervour(SkillTags);
		}
	}

	// PAID ONCE FOR THE WHOLE ATTACK, BEFORE ITS FIRST BLOW. Bought With Ruin:
	// "Each enemy your melee attack hits beyond the first costs 2 Fervour".
	// Nothing is bought or paid by a character without the node, by an attack
	// that struck one enemy, or by one the character cannot pay for.
	AttackIncreasedDamageBoughtPercent =
		UCataclysmFervour::BuyDamageForEnemiesStruckTogether(
			GetAbilitySystemComponentFromActorInfo(), SkillTags,
			AttackEnemiesStruckTogether);

	// AND CLEAVE'S TRADE, ONCE FOR THE WHOLE ATTACK, before Berserking spends what is left: "Each enemy hit beyond the
	// first costs 5 Fervour and generates 3 Fervour per point if Fervour was available to pay the cost." Nothing for a
	// character without `fervour_cost_per_extra_enemy_hit`, or an attack that struck one enemy. The Fervour spends,
	// 2026-11-25.
	FCataclysmWarFervour::TradeForEnemiesStruckTogether(
		GetAbilitySystemComponentFromActorInfo(), SkillTags, AttackEnemiesStruckTogether);

	// AND BERSERKING'S SPEND, ONCE FOR THE WHOLE ATTACK, INTO THE SAME SUM: "your next melee attack consumes all Fervour.
	// For each point of Fervour consumed that attack deals +10% bonus damage per point invested." Nothing for a
	// character with Berserking not armed, an attack its melee-scoped row does not reach, or one that struck nobody.
	// The Berserker's states, 2026-11-25.
	AttackIncreasedDamageBoughtPercent +=
		FCataclysmBerserkerStates::SpendBerserking(
			GetAbilitySystemComponentFromActorInfo(), SkillTags,
			AttackEnemiesStruckTogether, CollapseSpentForBerserking);
	// COUNTED ONCE, by the first attack of the use that struck somebody.
	if (AttackEnemiesStruckTogether > 0)
	{
		CollapseSpentForBerserking = 0.0f;
	}
	return true;
}

void UCataclysmSkillTemplate::EndAttack()
{
	AttackEnemiesStruckTogether = -1;
	AttackIncreasedDamageBoughtPercent = 0.0f;
	// AND THE FULL-POOL SNAPSHOT, the War trees' slice E1 (2026-11-27): no attack in hand, so nothing began full.
	if (UCataclysmAbilitySystemComponent* Attacking =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		Attacking->SetAttackBeganAtFullFervour(false);
		// AND NO BITE IS PAID FOR BY AN ATTACK THAT IS OVER: Bite Off More of The Maw's tree (2026-12-22).
		UCataclysmMawPrey::NoteAttackEnded(Attacking);
		// AND NO FIRST BLOW IS PENDING: a blow after the attack is no attack's first. Seismic Slam, 2026-12-18.
		Attacking->SetAttacksFirstHitPending(false);
	}
}

AActor* UCataclysmSkillTemplate::Avatar() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	return Info ? Info->AvatarActor.Get() : nullptr;
}

const ACataclysmMinion* UCataclysmSkillTemplate::CastingDevice() const
{
	return bFreeRepeatHasOrigin ? Cast<ACataclysmMinion>(FreeRepeatCastBy.Get()) : nullptr;
}

bool UCataclysmSkillTemplate::ItsGadgetIsGone() const
{
	if (!bCastByASkillGadget)
	{
		return false;
	}
	// A GADGET WHOSE SCRAP IS A TRAP NOW IS GONE TOO: it is the same actor and no gadget any more.
	const ACataclysmMinion* const Gadget = Cast<ACataclysmMinion>(FreeRepeatCastBy.Get());
	return !IsValid(Gadget) || UCataclysmSkillEffects::IsDead(Gadget) || !Gadget->IsSkillGadget();
}

FVector UCataclysmSkillTemplate::CastOrigin() const
{
	// THE PLACE A FREE START WAS GIVEN, and otherwise where the caster stands. Ruled 2026-10-14.
	if (bFreeRepeatHasOrigin)
	{
		return FreeRepeatOrigin;
	}
	// AND WHERE THE BODY IT STARTS FROM IS (DEM-STF-H-6, 2026-12-18; Gathering Dark, 2026-12-21). See `StartsFrom`.
	if (StartsFrom.IsSet())
	{
		return StartsFrom.Place();
	}
	const AActor* Self = Avatar();
	return Self ? Self->GetActorLocation() : FVector::ZeroVector;
}

FVector FCataclysmUseStart::Place() const
{
	const AActor* Standing = Body.Get();
	return Standing ? Standing->GetActorLocation() : At.Get(FVector::ZeroVector);
}

void UCataclysmSkillTemplate::StartFrom(AActor* Body)
{
	StartsFrom = FCataclysmUseStart();
	if (IsValid(Body))
	{
		StartsFrom.Body = Body;
		StartsFrom.At = Body->GetActorLocation();
	}
}

void UCataclysmSkillTemplate::ChooseWhereItStarts(AActor* NamedByARow, bool bAimedAnew)
{
	// A COPY STARTS WHERE IT WAS TOLD TO: a gadget's and a trap's from their place, a follower's from the follower, which
	// is its avatar. "Your Heavy skills" are the ones the player uses.
	if (bFreeRepeatHasOrigin || !FreeRepeatCastBy.IsExplicitlyNull())
	{
		return;
	}
	// FOLLOW THROUGH REPEATS A USE, SO IT STARTS WHERE THAT USE DID, and it has looked for its enemy from there. A free start
	// on an instance of its own, a row's second swing, has no use before it and chooses by the same aim as the first.
	if (bFreeRepeat && LastStart.IsSet() && !bAimedAnew)
	{
		StartsFrom = LastStart.GetValue();
		return;
	}
	StartFrom(NamedByARow ? NamedByARow
						  : UCataclysmNecromancerArmy::MinionASkillStartsFrom(Avatar(), SkillTags, AimPointAsAimed()));
	if (!bFreeRepeat)
	{
		LastStart = StartsFrom;
	}
}

FVector UCataclysmSkillTemplate::WhereARepeatStarts() const
{
	if (LastStart.IsSet() && LastStart->IsSet())
	{
		return LastStart->Place();
	}
	const AActor* Self = Avatar();
	return Self ? Self->GetActorLocation() : FVector::ZeroVector;
}

FCataclysmWeaponSkill UCataclysmSkillTemplate::RowForItsTrap() const
{
	// EVERY FIELD `UCataclysmWeaponSkills::StampOnto` WRITES, read back, so the trap's later cast is stamped with what
	// this one was: its numbers, its tags, its own figures and the slot it was made for.
	FCataclysmWeaponSkill Row;
	Row.Slot = Slot != ECataclysmAbilitySlot::None ? Slot : GetDesignedSlot();
	Row.DesignedSlot = GetDesignedSlot();
	Row.Name = SkillName;
	Row.RowName = SkillRow;
	Row.Description = SkillDescription;
	Row.Shape = Shape();
	// AS STAMPED, not as this use's rows left them (issue #3098): the trap's cast is a skill of its own, and its own
	// `PreActivate` applies the player's rows when it goes off. Copying `Params` would apply them twice.
	Row.Params = StampedParamsOf();
	Row.Tags = SkillTags;
	Row.CritChancePercent = CritChancePercent;
	Row.DamagePercent = DamagePercentOverride;
	Row.Cooldown = CooldownOverride;
	Row.ManaCost = ManaCostOverride;
	Row.FervourCost = FervourCostOverride;
	return Row;
}

bool UCataclysmSkillTemplate::PlaceItsTrapInstead()
{
	if (!Params.bPlacesTrap)
	{
		return false;
	}

	// W8 (issue #2972, slice WS3): THE USE PLACES THE TRAP AND DOES NOTHING ELSE. Placed where the use is cast from: for a
	// press the caster's feet (T3), or those of the minion it starts from (Gathering Dark, 2026-12-21). A use that places
	// none (the type row missing) has still been paid for, as a press of a converted slot that placed nothing is not; the
	// type row is generated with the game, so it is a broken build and not a play state. Logged by `PlaceRowTrap`.
	// THROWN RATHER THAN PLACED while `trap_thrown_metres` gives this skill a reach (WAR-DAG-S-3, ruled 2026-12-09): at
	// the aim clamped to that reach, at the caster's height as `AimedPointWithin` gives it, then moved up or down by as
	// much as the floor under it differs from the floor under the cast origin, so the trap stands as high above the
	// ground it lands on as a trap at the feet stands above the caster's. Left at the caster's height where either
	// floor is not found: a point out over the void, and every test world that builds no geometry.
	// THE LANDING RULE IS `ThrownLandingWithin`, shared with the thrown self-buff ground (WAR-DAG-P-4) since 2026-12-10.
	// WORN RATHER THAN PLACED while `trap_worn_rearm_seconds` gives this skill a figure (WAR-WHP-S-2, accepted
	// 2026-12-13): at the player's feet, and then kept on the player (`ACataclysmMinion::WearOn`). A NEW PRESS TAKES OFF
	// THE TRAP THIS KEY ALREADY HAS WORN first (ruled Q3 of batch 7), so one is worn at a time. Not thrown even when a
	// row would throw it: a trap thrown away from the player is not worn.
	if (AActor* Self = Avatar())
	{
		const float WornRearmSeconds = TrapWornRearmSeconds();
		const float ThrownCm = TrapThrownCm();
		const FVector Ahead = AimDirection();
		FVector Place = CastOrigin();
		if (WornRearmSeconds > 0.0f)
		{
			ACataclysmMinion::TakeOffWornTrapsOf(Self, RowForItsTrap().Slot);
		}
		else if (ThrownCm > 0.0f)
		{
			Place = ThrownLandingWithin(ThrownCm);
		}
		else if (Params.TrapLaidAheadCm > 0.0f)
		{
			Place = LaidFrom(Place, Ahead, Params.TrapLaidAheadCm);
		}
		else if (const FVector2D ByTheWeapon = FCataclysmMinionBodies::PutDownAt(RowForItsTrap().RowName);
				 !ByTheWeapon.IsZero() && FVector::DistSquared2D(Place, Self->GetActorLocation()) < 1.0)
		{
			// WHERE THE WEAPON'S POINT GOES IN, beside the foot (Impaler, the order of 2026-12-30: "where the point went in, beside the foot and clear of the
			// body"). ONLY ITS PLAYER'S OWN HAND puts it there, and only onto floor: over nothing, and short of a wall, it lies at the feet as before.
			const FVector Along = Ahead.GetSafeNormal2D();
			const FVector Way = Along * ByTheWeapon.X + FVector::CrossProduct(FVector::UpVector, Along) * ByTheWeapon.Y;
			const FVector There = LaidFrom(Place, Way.GetSafeNormal(), static_cast<float>(Way.Size()));
			float FloorZ = 0.0f;
			if (FVector::Dist2D(Place, There) > Way.Size() - 1.0 && CataclysmEffectPlacement::FloorSurfaceUnder(Self->GetWorld(), There, FloorZ))
			{
				Place = There;
			}
		}
		// AND STANDING FOR EACH ENEMY ONCE, FOR A TIME, INSTEAD OF BEING USED UP BY THE FIRST, while
		// `trap_cuts_each_for_seconds` gives this skill a figure (WAR-DAG-H-2, 2026-12-21). THE TRAP TAKES IT FROM THE ROW
		// (`ACataclysmMinion::CastAs`), so a second one Scattershot places stands so too.
		FCataclysmWeaponSkill ItsRow = RowForItsTrap();
		const float CutsEachSeconds = TrapCutsEachForSeconds();
		if (CutsEachSeconds > 0.0f)
		{
			ItsRow.Params.TrapLifeSeconds = CutsEachSeconds;
			ItsRow.Params.bTrapStrikesEach = true;
		}
		ACataclysmMinion* Placed = ACataclysmMinion::PlaceRowTrap(Self, ItsRow, Place, /*bReservesFervour=*/true,
																	 /*Beside=*/nullptr, &Ahead);
		PutInItsVolley(Placed);
		if (Placed && ThrownCm > 0.0f && WornRearmSeconds <= 0.0f)
		{
			// ALONG THE GROUND TO WHERE IT LIES, for a skill that shows it.
			DrawItsOwnEffects(ECataclysmVisualMoment::Step, CastOrigin(), Placed->GetActorLocation());
		}
		if (Placed && WornRearmSeconds > 0.0f)
		{
			Placed->WearOn(Self, WornRearmSeconds);
		}
	}
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(),
			   /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
	return true;
}

FCataclysmWeaponSkill UCataclysmSkillTemplate::RowForALeftTrap() const
{
	// THIS SKILL'S OWN ROW, so the mine is this skill's: its name, tags, slot and figures (issue #2972, slice WS3).
	return LeftTrapRowFrom(RowForItsTrap());
}

FCataclysmWeaponSkill UCataclysmSkillTemplate::LeftTrapRowFrom(FCataclysmWeaponSkill Row)
{
	const FCataclysmSkillShapeParams Source = Row.Params;
	Row.Shape = ECataclysmSkillShape::Strike;

	// AND ONLY THE TRAP'S NUMBERS, so nothing of the move or the throw -- a range, a mode, a rack, a delay, a ground --
	// reaches the strike the trap casts. A blast all round, centred on the enemy that sets it off.
	FCataclysmSkillShapeParams Blast;
	Blast.bPlacesTrap = true;
	Blast.RadiusCm = Source.TrapBlastRadiusCm;
	Blast.AngleDegrees = 360.0f;
	Blast.TrapTriggerRadiusCm = Source.TrapTriggerRadiusCm;
	Blast.TrapArmingSeconds = Source.TrapArmingSeconds;

	// AND THE SLICE WS4c KEYS THAT ARE THE TRAP'S OWN (issue #2972), each copied by name because this blast copies
	// nothing else: its life and its striking each enemy once (P16, read by `ACataclysmMinion::PlaceRowTrap` and the
	// trap's step), and the ailment its blast lays (P17), at the row's stated magnitude or the ailment's normal damage.
	// A TRAP THAT STRIKES EACH ENEMY ONCE STRIKES THAT ENEMY ALONE: "each enemy struck once, by a 1 m blast centred on it
	// and capped to it" (the coordinating session's ruled reading of Vanishing Trap), so its blast takes one target, the
	// enemy at its centre, which is the nearest.
	Blast.TrapLifeSeconds = Source.TrapLifeSeconds;
	Blast.bTrapStrikesEach = Source.bTrapStrikesEach;
	if (Source.bTrapStrikesEach)
	{
		Blast.MaxTargets = 1;
	}
	if (!Source.TrapAilment.IsEmpty())
	{
		Blast.Ailment = Source.TrapAilment;
		Blast.AilmentMagnitude = Source.TrapAilmentMagnitude > 0.0f ? Source.TrapAilmentMagnitude : 1.0f;
	}
	Row.Params = Blast;

	// AND NONE OF THE DELIVERY TAGS (issue #3260, 2026-12-21), as the ground a skill leaves carries none: Grapple is a
	// melee charge and the mine it leaves is not a melee blow. With the tag the blast spent what Nothing Wasted held for
	// the player's next melee attack, and the rows naming melee raised it. `Type.Trap` stays, so a row naming traps reaches
	// it. A trap a skill PLACES (`RowForItsTrap`, Gut Wire and Impaler) keeps the skill's tags: its blast is the skill.
	Row.Tags = WithoutDeliveryTags(Row.Tags);

	// AND THE AREA TAG, for a blast that strikes everything in its circle: it grows with area of effect and is not evaded, as
	// Proximity Mine's (2026-12-23). HERE AND NOT ON GRAPPLE'S ROW, where it would also widen the strip the charge strikes.
	// Not for a trap that strikes one enemy only, Vanishing Trap's blade.
	if (!Source.bTrapStrikesEach)
	{
		const FGameplayTag Area = FGameplayTag::RequestGameplayTag(FName(UCataclysmSkillEffects::PointBlankAreaTagName),
																   /*ErrorIfNotFound=*/false);
		if (Area.IsValid())
		{
			Row.Tags.AddTag(Area);
		}
	}
	return Row;
}

ACataclysmMinion* UCataclysmSkillTemplate::LeaveTrapAt(const FVector& Where)
{
	AActor* Self = Avatar();
	if (!Self || !Params.LeavesATrap())
	{
		return nullptr;
	}
	// RESERVING NOTHING, still, after the Saboteur rework's slice (a) gave a trap skill's trap a reserve (2026-12-02):
	// a left trap is a by-product of a move or a volley (Q5 of that approval), and Artillery Barrage states "Mines from
	// this ability reserve no Fervour".
	ACataclysmMinion* const Left =
		ACataclysmMinion::PlaceRowTrap(Self, RowForALeftTrap(), Where, /*bReservesFervour=*/false);
	PutInItsVolley(Left);
	return Left;
}

FVector UCataclysmSkillTemplate::AimPoint() const
{
	const FVector Aimed = AimPointAsAimed();

	// A FREE REPEAT FIRES WHERE ITS SOURCE FIRED, which was already turned; a use with no offset is not turned at all.
	if (bFreeRepeat || FMath::IsNearlyZero(ThisUseAimOffsetDegrees))
	{
		return Aimed;
	}

	// TURNED ABOUT WHERE THE USE IS CAST FROM, along the ground, keeping its distance and its height: the shot goes
	// as far as it would have, the stated angle off the line it would have taken. D3-4.
	const FVector Origin = CastOrigin();
	const FVector Along(Aimed.X - Origin.X, Aimed.Y - Origin.Y, 0.0);
	if (Along.IsNearlyZero())
	{
		return Aimed;
	}
	const FVector Turned = Along.RotateAngleAxis(ThisUseAimOffsetDegrees, FVector::UpVector);
	return FVector(Origin.X + Turned.X, Origin.Y + Turned.Y, Aimed.Z);
}

float UCataclysmSkillTemplate::MostAimOffsetDegrees() const
{
	if (GetDesignedSlot() == ECataclysmAbilitySlot::BasicAttack)
	{
		return 0.0f;
	}
	const UCataclysmAbilitySystemComponent* Aiming =
		Cast<const UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Aiming
		? FMath::Clamp(Aiming->StatForSkill(FName(UCataclysmAbilitySystemComponent::AimOffsetDegreesStat), SkillTags, 0.0f),
					   0.0f, 180.0f)
		: 0.0f;
}

void UCataclysmSkillTemplate::DrawThisUsesAimOffset()
{
	ThisUseAimOffsetDegrees = 0.0f;
	const float Most = MostAimOffsetDegrees();
	if (Most <= 0.0f)
	{
		return;
	}
	const float Pinned = CVarCataclysmAimOffsetRoll.GetValueOnGameThread();
	const float Share = Pinned >= 0.0f ? FMath::Clamp(Pinned, 0.0f, 100.0f) / 100.0f : FMath::FRand();
	ThisUseAimOffsetDegrees = FMath::Lerp(-Most, Most, Share);
}

FCataclysmUseFigures UCataclysmSkillTemplate::FiguresOfThisUse() const
{
	FCataclysmUseFigures Figures;
	Figures.UseNumber = UseNumber;
	Figures.IncreasePercent = LastNextUseIncreasePercent;
	Figures.MoreMultiplier = LastNextUseMoreMultiplier;
	Figures.bDealsNoDamage = bThisUseDealsNoDamage;
	Figures.MetresMoved = LastMetresMovedBeforeUse;
	Figures.HealthCostPercent = LastHealthCostPercentOfMaximum;
	Figures.HitsAllWithinCm = ThisUseHitsAllWithinCm;
	Figures.FervourSpent = FervourSpentByThisUse;
	Figures.CastBy = FreeRepeatCastBy;
	Figures.Start = StartsFrom;
	Figures.HowFullItWas = HowFullItsBlowIs();
	return Figures;
}

void UCataclysmSkillTemplate::TakeTheFiguresOf(const FCataclysmUseFigures& First)
{
	UseNumber = First.UseNumber;
	LastNextUseIncreasePercent = First.IncreasePercent;
	LastNextUseMoreMultiplier = First.MoreMultiplier;
	bThisUseDealsNoDamage = First.bDealsNoDamage;
	LastMetresMovedBeforeUse = First.MetresMoved;
	LastHealthCostPercentOfMaximum = First.HealthCostPercent;
	ThisUseHitsAllWithinCm = First.HitsAllWithinCm;
	FervourSpentByThisUse = First.FervourSpent;
	StartsFrom = First.Start;
	MarkTheUseAsSpendingFervour();
}

bool UCataclysmSkillTemplate::IsAPlayersOwnUse() const
{
	const UAbilitySystemComponent* const User = GetAbilitySystemComponentFromActorInfo();
	return !bFreeRepeat && User && Cast<ACataclysmPlayerState>(User->GetOwnerActor());
}

FCataclysmAsAnEarlierUse::FCataclysmAsAnEarlierUse(const UGameplayAbility* InSkill, const FCataclysmUseFigures& Earlier)
{
	// THE SKILL IS HELD AS ONE NOBODY CHANGES by what it sent out; what is done here is done in its name, as a shot's burst
	// is (`FCataclysmShotsBurst`).
	UCataclysmSkillTemplate* const Its = const_cast<UCataclysmSkillTemplate*>(Cast<const UCataclysmSkillTemplate>(InSkill));
	if (!Its || Its->UseNumber == Earlier.UseNumber)
	{
		return;
	}
	Skill = Its;
	UseThatRuns = Its->FiguresOfThisUse();
	NumberPutIn = Earlier.UseNumber;
	Its->TakeTheFiguresOf(Earlier);
}

FCataclysmAsAnEarlierUse::~FCataclysmAsAnEarlierUse()
{
	// ONLY WHILE IT HOLDS THE NUMBER PUT IN: a use that began meanwhile has written figures of its own, and keeps them.
	if (UCataclysmSkillTemplate* const Its = Skill.Get(); Its && Its->UseNumber == NumberPutIn)
	{
		Its->TakeTheFiguresOf(UseThatRuns);
	}
}

void UCataclysmSkillTemplate::BeginANewUse()
{
	UCataclysmAbilitySystemComponent* Using =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	UseNumber = Using ? Using->BeginAUse() : 0;
	// AND WHICH CAST OF A GADGET'S VOLLEY IT IS, asked of who cast it: a gadget whose volley is being fired, or a trap such
	// a cast placed. 2026-12-21. None for every other use.
	if (const ACataclysmMinion* const CastBy = Using ? Cast<ACataclysmMinion>(FreeRepeatCastBy.Get()) : nullptr)
	{
		Using->NoteCastOfAVolley(UseNumber, CastBy->CastOfAVolleyFor(UseNumber));
	}
	DrawThisUsesAimOffset();
}

bool UCataclysmSkillTemplate::IsACastOfAVolley() const
{
	const UCataclysmAbilitySystemComponent* Using =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Using && Using->CastOfAVolley(UseNumber) != nullptr;
}

void UCataclysmSkillTemplate::LeaveOutWhomAnotherCastStruck(TArray<AActor*>& Found, int32 AtMost) const
{
	const UCataclysmAbilitySystemComponent* Using =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Using || !Using->CastOfAVolley(UseNumber))
	{
		return;
	}
	Found.RemoveAll([this, Using](const AActor* One) { return !Using->MayStrikeInItsVolley(UseNumber, One); });
	if (AtMost > 0 && Found.Num() > AtMost)
	{
		Found.SetNum(AtMost);
	}
}

void UCataclysmSkillTemplate::PutInItsVolley(ACataclysmMinion* Trap) const
{
	const UCataclysmAbilitySystemComponent* Using =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const FCataclysmCastOfAVolley* Which = Using ? Using->CastOfAVolley(UseNumber) : nullptr;
	if (Trap && Which)
	{
		Trap->PlacedByACastOfAVolley = *Which;
		// AND THE SECOND TRAP SCATTERSHOT BROUGHT, which this cast placed too (2026-12-22).
		if (ACataclysmMinion* const Second = Trap->ScattershotsSecond.Get())
		{
			Second->PlacedByACastOfAVolley = *Which;
		}
	}
}

bool UCataclysmSkillTemplate::RefusedAsTheSameSkillTwice(const UAbilitySystemComponent* AbilitySystem,
														 FGameplayAbilitySpecHandle Handle) const
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	return Cataclysm && GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack
		&& Cataclysm->IsTheLastSkillUsed(Handle)
		&& Cataclysm->StatForSkill(FName(UCataclysmAbilitySystemComponent::SameSkillTwiceRefusedStat), SkillTags, 0.0f)
			   > 0.0f;
}

FVector UCataclysmSkillTemplate::AimPointAsAimed() const
{
	// FOLLOW THROUGH'S REPEAT IS AIMED AT THE ENEMY IT WAS MADE FOR, never at the
	// cursor. Issue #1515, ruled 2026-09-24.
	if (bFreeRepeat)
	{
		return FreeRepeatAim;
	}

	// AND A CLICK ATTACK IS AIMED AT THE ENEMY CLICKED, not at the cursor. Ruled 2026-10-16 (P7-b). The basic attack's
	// swing at a chosen enemy sets it, and a strike a row has carried to an enemy for its swing; see `ClickedTarget`.
	if (const AActor* Clicked = ClickedTarget.Get())
	{
		return Clicked->GetActorLocation();
	}

	const AActor* Self = Avatar();
	const FVector Fallback = Self ? Self->GetActorLocation() : FVector::ZeroVector;

	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	APlayerController* Controller = Info ? Info->PlayerController.Get() : nullptr;
	if (!Controller)
	{
		// An enemy or a minion using a skill. There is no cursor, so the caster's
		// own position is the only answer available.
		return Fallback;
	}

	// THE GAME'S OWN CONTROLLER SAYS WHERE ITS CURSOR POINTS, and an enemy under it is aimed at itself rather than at
	// the floor behind it. Issue #2870: the visibility trace passes through every creature, so a cursor on a creature's
	// body aimed at the ground beyond its feet, and a narrow swing at a creature beside the character went past it.
	// See `ACataclysmPlayerController::AimPointUnderCursor`.
	if (const ACataclysmPlayerController* Cataclysm = Cast<ACataclysmPlayerController>(Controller))
	{
		FVector UnderCursor;
		return Cataclysm->AimPointUnderCursor(UnderCursor) ? UnderCursor : Fallback;
	}

	// ANY OTHER PLAYER CONTROLLER, which nothing in the game is: the floor trace alone, as before.
	FHitResult Hit;
	if (Controller->GetHitResultUnderCursor(ECollisionChannel::ECC_Visibility,
											/*bTraceComplex=*/true, Hit))
	{
		return Hit.Location;
	}

	// The cursor is over the sky or past the edge of the floor. Falling back to
	// the caster is what makes a targeted skill fire at their feet rather than
	// at the world origin, which is where an un-hit trace would otherwise put it.
	return Fallback;
}

FVector UCataclysmSkillTemplate::AimDirection() const
{
	const AActor* Self = Avatar();
	if (!Self)
	{
		return FVector::ForwardVector;
	}

	// FROM WHERE THE USE IS CAST, which is the caster's own place unless a free start was given another. Ruled
	// 2026-10-14. The fallback below is still the caster's own facing.
	FVector Direction = AimPoint() - CastOrigin();
	Direction.Z = 0.0f;

	// Nearly zero means the cursor is on the caster, or there is no cursor at
	// all. Either way there is no aimed direction, so the character's own facing
	// is the only sensible answer -- and it is never the zero vector.
	//
	// OR THE WAY A TRAP POINTS, for a trap's cast at the very place it is cast from (2026-12-23): see `FreeRepeatFacing`.
	if (Direction.IsNearlyZero())
	{
		FVector Facing = bFreeRepeat && !FreeRepeatFacing.IsNearlyZero() ? FreeRepeatFacing : Self->GetActorForwardVector();
		Facing.Z = 0.0f;
		return Facing.IsNearlyZero() ? FVector::ForwardVector : Facing.GetSafeNormal();
	}

	return Direction.GetSafeNormal();
}

FVector UCataclysmSkillTemplate::LaidFrom(const FVector& From, const FVector& Way, float Cm) const
{
	const AActor* Self = Avatar();
	const UWorld* World = Self ? Self->GetWorld() : nullptr;
	FVector Place = From + Way * Cm;
	// SHORT OF A WALL THAT STANDS NEARER, by the sight a flicker asks (`UCataclysmStrikeSkill::NoWallHides`), so the trap is
	// never laid inside a wall or on its far side.
	if (World)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmLaidAhead), /*bInTraceComplex=*/false, Self);
		Query.AddIgnoredActor(FreeRepeatCastBy.Get());
		FHitResult Wall;
		if (World->LineTraceSingleByChannel(Wall, From, Place, ECC_Visibility, Query))
		{
			Place = From + Way * FMath::Max(0.0f, Wall.Distance - LaidShortOfAWallCm);
		}
	}
	return OnTheFloorAsAt(From, Place);
}

FVector UCataclysmSkillTemplate::ThrownLandingWithin(float ReachCm) const
{
	return OnTheFloorAsAt(CastOrigin(), AimedPointWithin(ReachCm));
}

FVector UCataclysmSkillTemplate::OnTheFloorAsAt(const FVector& Origin, FVector Landing) const
{
	const AActor* Self = Avatar();
	const UWorld* World = Self ? Self->GetWorld() : nullptr;
	float OriginFloorZ = static_cast<float>(Origin.Z);
	float LandingFloorZ = static_cast<float>(Landing.Z);
	if (World && CataclysmEffectPlacement::FloorSurfaceUnder(World, Origin, OriginFloorZ)
		&& CataclysmEffectPlacement::FloorSurfaceUnder(World, Landing, LandingFloorZ))
	{
		Landing.Z += LandingFloorZ - OriginFloorZ;
	}
	return Landing;
}

FVector UCataclysmSkillTemplate::AimedPointWithin(float RangeCm) const
{
	const AActor* Self = Avatar();
	if (!Self)
	{
		return FVector::ZeroVector;
	}

	// FROM WHERE THE USE IS CAST, ruled 2026-10-14: see `CastOrigin`.
	const FVector Origin = CastOrigin();
	if (RangeCm <= 0.0f)
	{
		return Origin;
	}

	// Clamped to the range, so aiming past a skill's reach fires it as far as it
	// goes rather than refusing. Held at the caster's own height, because a
	// cursor trace lands on the floor and a projectile starting at the floor
	// would pass under everything it should hit.
	const FVector Aim = AimPoint();
	FVector Offset = FVector(Aim.X, Aim.Y, Origin.Z) - Origin;
	if (Offset.IsNearlyZero())
	{
		// A CAST GIVEN ITS PLACE AND AIMED AT THAT PLACE LANDS THERE (2026-12-23): a trap's, "centered on the triggering
		// enemy", which came down a whole range past that enemy until then.
		return bFreeRepeatHasOrigin ? Origin : Origin + AimDirection() * RangeCm;
	}
	if (Offset.SizeSquared() > RangeCm * RangeCm)
	{
		Offset = Offset.GetSafeNormal() * RangeCm;
	}
	return Origin + Offset;
}

float UCataclysmSkillTemplate::HitTargets(const TArray<AActor*>& Targets,
										  float DamagePercent)
{
	// THE CAST OF A TRAP OF A RING SET OFF TOGETHER (`ACataclysmMinion::WentOffTogetherWith`, the shotgun stat ruled
	// 2026-12-05): an enemy another trap of the ring struck is not struck by this one, and an enemy this one's blow lands
	// on is noted for the traps after it. "LANDS" IS `BlowLandedOn`: the blow was sent and not evaded, which is a
	// projectile's rule (`ACataclysmProjectile::JoinsAUse`). Every other use, and a ring whose skill can shotgun, hits
	// every target as before.
	//
	// AND A CAST OF A GADGET'S VOLLEY (`FCataclysmVolley`, 2026-12-21) by the same rule: an enemy another cast struck is
	// left out, so it is not counted among those struck together. ONE THIS CAST'S BLOW LANDS ON IS NOTED BY
	// `UCataclysmSkillEffects::ApplyDirectDamage`, which knows whom a use held to one enemy struck; a skill that deals
	// nothing by design never reaches it, and is noted here.
	const ACataclysmMinion* const CastingTrap = ACataclysmMinion::SkillTrapCasting(this);
	FCataclysmStruckOnce* const Together = CastingTrap ? CastingTrap->WentOffTogetherWith.Get() : nullptr;
	UCataclysmAbilitySystemComponent* const Using =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const bool bOfAVolley = Using && Using->CastOfAVolley(UseNumber) != nullptr;
	if (!Together && !bOfAVolley)
	{
		return HitEveryTarget(Targets, DamagePercent);
	}
	TArray<AActor*> NotYetStruck;
	TArray<AActor*> LeftOut;
	for (AActor* One : Targets)
	{
		const bool bMayStrike = FCataclysmStruckOnce::MayStrike(Together, One)
			&& (!bOfAVolley || Using->MayStrikeInItsVolley(UseNumber, One));
		(bMayStrike ? NotYetStruck : LeftOut).Add(One);
	}
	const float Dealt = HitEveryTarget(NotYetStruck, DamagePercent);
	const bool bDealsNothing = (DamagePercent >= 0.0f ? DamagePercent : GetDamagePercent()) <= 0.0f;
	for (const AActor* One : NotYetStruck)
	{
		if (BlowLandedOn(One))
		{
			FCataclysmStruckOnce::NoteStruck(Together, One);
			if (bOfAVolley && bDealsNothing)
			{
				Using->NoteStruckInItsVolley(UseNumber, One);
			}
		}
	}
	// AND NO BLOW LANDED ON ONE LEFT OUT, for what the caller lays after the blow on each it landed on.
	for (const AActor* One : LeftOut)
	{
		EvadedLastBlow.AddUnique(One);
	}
	return Dealt;
}

float UCataclysmSkillTemplate::HitEveryTarget(const TArray<AActor*>& Targets, float DamagePercent)
{
	AActor* Self = Avatar();
	if (!Self || Targets.IsEmpty())
	{
		return 0.0f;
	}

	// "EACH OF YOUR SKILLS HITS AT MOST ONE ENEMY PER USE" (D1-1, the new-code drawbacks' slice 1, 2026-12-18): a use whose
	// user holds the row strikes one enemy of those in reach -- the one it has already struck, if it is among them, and
	// otherwise the NEAREST to where the use is cast from (Q4). `ApplyHit` refuses every other blow of the use as well;
	// choosing here is what makes the one struck the nearest rather than whichever the search listed first, and what
	// makes the attack count one enemy struck together rather than all of those in reach.
	TArray<AActor*> TheOneEnemy;
	const UCataclysmAbilitySystemComponent* Striker =
		Cast<const UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const bool bOneEnemyPerUse = Striker && UseNumber > 0
		&& Striker->StatForSkill(FName(UCataclysmAbilitySystemComponent::OneEnemyPerUseStat), SkillTags, 0.0f) > 0.0f;
	if (bOneEnemyPerUse)
	{
		// THE ONE IT HAS STRUCK, IF IT IS AMONG THEM; OTHERWISE THE NEAREST TO WHERE THE USE IS CAST FROM, which is the
		// user for a press and the trap or gadget for a cast made from one.
		const AActor* Already = Striker->EnemyStruckInUse(UseNumber);
		AActor* Chosen = nullptr;
		if (Already)
		{
			for (AActor* Candidate : Targets)
			{
				if (Candidate == Already)
				{
					Chosen = Candidate;
					break;
				}
			}
		}
		else
		{
			Chosen = UCataclysmAbilitySystemComponent::NearestEnemyOf(Targets, CastOrigin(), Self);
		}
		if (!Chosen)
		{
			return 0.0f;
		}
		TheOneEnemy.Add(Chosen);
	}
	const TArray<AActor*>& Struck = bOneEnemyPerUse ? TheOneEnemy : Targets;

	// WHAT THIS BLOW STRIKES TOGETHER, for its length: Martyr's Ember's echo counts them all struck (DEM-FST-P-3).
	TGuardValue<const TArray<AActor*>*> StrikingTogether(TargetsBeingStruck, &Struck);

	const float Percent = DamagePercent >= 0.0f ? DamagePercent : GetDamagePercent();

	// THIS SKILL'S OWN CRITICAL STRIKE CHANCE TRAVELS WITH EVERY BLOW IT DEALS.
	// It is -1 for every skill in the game today, which means "take the
	// character's attribute" and is exactly what happened before this existed.
	// Sent per hit rather than written onto the character because a character
	// holds six skills at once and has one CritChance attribute. Issue #657.
	FCataclysmHitDelivery Delivery;
	Delivery.CritChancePercent = CritChancePercent;

	// AND THE SHARE OF THE TARGET'S ARMOUR THIS SKILL'S BLOWS IGNORE, for the same reason: the row's, not the
	// character's. The War Crossbow's Armor Piercing Bolt (issue #2972, slice WS4a, `ArmourIgnored`). Nought for every
	// other row, which is what every blow carried before.
	Delivery.NamedArmorPenetrationPercent = Params.ArmourIgnoredPercent;

	// AND WHAT THIS SKILL JUST COST TRAVELS WITH EVERY BLOW IT DEALS, for the
	// same reason the critical strike chance does: it belongs to the skill
	// rather than to the character, and `ApplyHit` receives the skill's tags and
	// not the skill. The Masochist's Grand Tithe node is what reads it.
	// Issue #983.
	//
	// -1 UNTIL THE SKILL HAS BEEN USED, which cannot happen here: every one of
	// the eight skill shapes goes through `CommitAndBegin` first, and that calls
	// `PayHealthCost`, which writes this on every use whether it charged
	// anything or not.
	Delivery.SkillHealthCostPercent = LastHealthCostPercentOfMaximum;

	// AND HOW FAR THE CHARACTER HAD WALKED BEFORE THIS USE, for the same reason
	// again: Headlong asks about the attack, and `CommitAndBegin` measured it when
	// the skill was paid for. Issue #41, slice 2.
	Delivery.MetresMovedBeforeBlow = LastMetresMovedBeforeUse;

	// AND HOW FAR A CHARGE HAS GONE, WITH THE RANGE IT USED, WHEN THE SKILL IS A
	// CHARGE DEALING ITS OWN BLOW. Ruled 2026-10-08. A different distance from
	// the one above: that is the walk before the press, this is the ground the
	// skill covered after it. Both are -1 except inside
	// `UCataclysmMovementSkill::HitScaledAsACharge`, so every other skill's blow
	// carries nothing and the scale `share_of_range_moved` gives it nothing.
	Delivery.MetresCharged = BlowMetresCharged;
	Delivery.ChargeRangeMetres = BlowChargeRangeMetres;

	// AND THIS SKILL ITSELF, SO WHAT IT HITS CAN NAME IT. Issue #41, slice 4.
	// Carried on the effect context; see `FCataclysmHitDelivery::Skill`.
	Delivery.Skill = this;
	// AND WHAT IT LAYS ITSELF BELOW, or a running buff lays with it, which the blow does not roll as well.
	Delivery.AilmentsItsSkillLays = AilmentsABlowLays(Self, Params.bBurns, Params.Ailment);
	Delivery.UseNumber = UseNumber; // D1-1: this use's blow.
	Delivery.bOnlyRepeatsAHit = bLaterBlowOfAUse; // Fault's second, which One Body does not pass on.

	// AND WHERE THIS USE WAS CAST FROM, when that was not the player's own place: a gadget's copy (ruled 2026-10-14), or a
	// use that starts from another body (`StartsFrom`). The distance to the target is then measured from there; see
	// `FCataclysmHitDelivery::bStruckFromAPoint`.
	Delivery.bStruckFromAPoint = StartsElsewhere();
	Delivery.StruckFromPoint = CastOrigin();
	// AND THE AREA IT STRIKES, when it strikes one.
	Delivery.StruckArea = StrikingArea;

	// AND HOW MANY ENEMIES THIS ATTACK STRUCK TOGETHER, with any damage it bought
	// with Fervour. Issue #1515. Begun here only when no attack is already in
	// progress -- `HitScaled` begins one for a whole Consume split -- so every
	// caller that deals its group in one call counts these targets. Counted and
	// paid before the first blow is priced.
	const bool bBeganAttack = BeginAttackOn(Struck);
	ON_SCOPE_EXIT
	{
		if (bBeganAttack)
		{
			EndAttack();
		}
	};

	// THIS USE'S OWN TARGETS ARE STRUCK BY ITS BLOW, so none of them is struck again by the chain of a body thrown into
	// it (Molten Crush, DEM-HAM-H-1, 2026-12-18). Before the first blow. Nothing with no row.
	NoteThrownIntoOthersTargets(Struck);
	// AND THOSE ONE BODY WILL PASS THE BLOW TO, so an attack that strikes them too does not price as one that strikes one enemy.
	Delivery.EnemiesStruckTogether =
		UCataclysmNeighbourHits::StruckTogether(Self, Struck, AttackEnemiesStruckTogether);
	Delivery.IncreasedDamageBoughtPercent = AttackIncreasedDamageBoughtPercent;
	BoughtByTheLastStrike = AttackIncreasedDamageBoughtPercent;

	// AND WHAT THIS USE SPENT FROM NEXT-USE CHARGES, into the same sum. Issue
	// #1833, phase 2.
	Delivery.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	Delivery.DamageMultiplierSpent = LastNextUseMoreMultiplier;

	float Total = 0.0f;

	// EVERYTHING THIS USE PINNED, KEPT SO THAT `OnDeath=Release` CAN BIND IT
	// AFTERWARDS. The Spear's Skewer: "the whole line is held together for 4
	// seconds. Killing any one of them frees the rest." The line is not known
	// until every target has been dealt with, so it cannot be bound inside the
	// loop. Empty for every skill that does not pin, which is all but four.
	TArray<AActor*> Pinned;

	// AND WHATEVER EVADED, FOR THE CALLER TO READ AFTERWARDS. Issue #1156. A
	// Strike lays its named curses in its own loop after this function returns,
	// so it needs to know which of the targets the swing actually touched.
	// Emptied here rather than added to, so it describes this set of blows and
	// not an older one.
	EvadedLastBlow.Reset();

	// WHETHER ANYTHING AT ALL CONNECTED, which is what the mana paid on hit
	// reads at the end. A use that every target evaded pays the caster nothing.
	bool bAnyLanded = false;

	// HOW MANY ENEMIES THIS CALL'S BLOWS LANDED ON, carrying damage, for the
	// Fervour the Ravager's starting node pays for each. Issue #1515.
	int32 EnemiesHitForFervour = 0;

	for (AActor* Target : Struck)
	{
		// WHICH SIDE THIS BLOW CAME FROM, ASKED BEFORE IT LANDS. Three Dagger
		// rows want the answer and each wants it for something different: a
		// damage bonus here, a cooldown returned to a running buff below, and a
		// row that declares every one of its blows a rear hit outright.
		//
		// BEFORE THE HIT, BECAUSE THE HIT CAN MOVE WHAT IT STRUCK. Knockback and
		// the five forced-movement verbs are all applied further down this same
		// loop, and asking afterwards would judge a position the blow itself
		// created.
		//
		// `RearHits=1` WINS OUTRIGHT RATHER THAN BEING CHECKED AS WELL. The
		// Dagger's Everywhere at Once reads "striking each from behind as you
		// arrive", which is a statement about the skill and not about where the
		// player managed to stand. Making it merely likely -- by teleporting to
		// the far side and then measuring -- would leave the row's own sentence
		// depending on which way each creature happened to turn.
		//
		// MEASURED FROM WHERE THE USE IS CAST, ruled 2026-10-14: a gadget's copy strikes from the gadget's place, and a use
		// that starts from a minion from the minion's (Gathering Dark, 2026-12-21).
		// `IsBehind` ALSO ANSWERS YES FOR A STRIKER WHOSE OWN SKILL COUNTS ITS EVERY HIT AS FROM BEHIND (Slipstream's row
		// after a move, Grave Shroud's first seconds); a use cast from another place asks that beside the place.
		const bool bFromBehind = Params.bRearHits
			|| (StartsElsewhere() ? UCataclysmSkillEffects::IsBehindFrom(CastOrigin(), Target)
										|| UCataclysmSkillEffects::CountsEveryHitAsFromBehind(Self)
								  : UCataclysmSkillEffects::IsBehind(Self, Target));

		// AND A ROW MAY ASK FOR MORE DAMAGE WHEN IT IS. The Dagger's Emberpierce:
		// "the strike deals 40% more damage from behind."
		//
		// APPLIED TO THE SKILL'S OWN PERCENT, WHICH MAKES IT A `more` MULTIPLIER
		// IN THE DESIGN'S SENSE. `ApplyHit` takes this as the percent of weapon
		// damage the blow is worth and everything else -- the character's
		// increases, its own more multipliers, the target's mitigation -- is
		// applied to the result, so multiplying here composes with all of them
		// rather than summing into any of them. That is what the three-bucket
		// pipeline means by "more".
		float PercentThisBlow =
			bFromBehind && Params.MoreDamageFromBehind > 0.0f
				? Percent * (1.0f + Params.MoreDamageFromBehind / 100.0f)
				: Percent;

		// AND ANOTHER `more` OF ITS OWN AGAINST A HEAVILY ARMOURED TARGET, by the same reasoning: the War Greataxe's
		// Sundering Arc (issue #2972), "Heavily armored enemies take 20% more damage from this attack". Multiplied
		// onto the percent, so it composes with the one above rather than summing into it. "HEAVILY ARMOURED" IS THE
		// TARGET'S ARCHETYPE SHARE ABOVE 1.0 AND NOT ITS LIVE ARMOUR (`UCataclysmEnemyStrength::IsHeavilyArmoured`).
		if (Params.MoreAgainstHeavilyArmouredPercent > 0.0f && UCataclysmEnemyStrength::IsHeavilyArmoured(Target))
		{
			PercentThisBlow *= 1.0f + Params.MoreAgainstHeavilyArmouredPercent / 100.0f;
		}

		// AND WHAT A WORN ROW MULTIPLIES THIS SKILL'S BLOW ON THIS ENEMY BY (2026-12-21): Sundering Arc turned onto one
		// heavily armoured enemy, and Molten Crush on one on the floor. 1 for everybody else.
		PercentThisBlow *= MoreDamageMultiplierAgainst(Target);

		// WHAT BECAME OF THE BLOW, WHICH THE RETURN VALUE CANNOT SAY. Issue
		// #1156. `Dealt` is the figure this caster SENT; evasion, block, armour,
		// resistance and flat reduction are all applied afterwards inside the
		// target's own attribute set. `Resolved.bEvaded` is the only way to learn
		// that the blow never connected.
		FCataclysmDamageResult Resolved;
		// THE TARGET'S SHARE OF ITS HEALTH BEFORE THIS BLOW, for a row whose stagger is gated on it (the War Greatsword's
		// Executioner's Arc, "Enemies above 90% HP are staggered", issue #2972, slice WS4a): asked BEFORE THE HIT, so the
		// arc's own damage does not decide whether a fresh enemy is staggered. Below nought for every other row.
		const float HealthShareBeforeBlow =
			Params.StaggerAbovePercent > 0.0f ? CataclysmSkillTemplateHealth::ShareOf(Target) : -1.0f;
		// A SKILL THAT COUNTS EVERY HIT AS FROM BEHIND MARKS ITS STRIKER AROUND THE HIT, so From Behind's condition
		// holds for it whatever the geometry says (the Death trees' slice C6b1, 2026-11-25).
		UCataclysmAbilitySystemComponent* RearStriker =
			Params.bRearHits ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)) : nullptr;
		if (RearStriker)
		{
			RearStriker->SetStrikingFromBehindByRule(true);
		}
		const float Dealt = UCataclysmSkillEffects::ApplyHit(
			Self, Target, PercentThisBlow, SkillTags, Delivery, &Resolved);
		if (RearStriker)
		{
			RearStriker->SetStrikingFromBehindByRule(false);
		}
		Total += Dealt;

		// AN EVADED BLOW LANDED ON NOTHING, SO IT LEAVES NOTHING BEHIND.
		// Issue #1156, decided by the project owner on 2026-09-04: whether a
		// blow LANDED and whether it HURT are different questions, evasion
		// answers the first, and armour and resistance answer the second. So a
		// blow stopped dead by armour still burns, stuns and cracks the ground,
		// and a blow that was evaded does none of those.
		//
		// NOT THE SAME TEST AS `Dealt > 0`, AND SUBSTITUTING ONE FOR THE OTHER
		// BREAKS SOMETHING EITHER WAY. `Dealt` is zero for a Support skill whose
		// slot damage is zero by design, and issue #917 settled that such a skill
		// still applies the ailment its row states -- three rows depend on it.
		// `Dealt` is POSITIVE for an evaded blow, which is this issue.
		const bool bLanded = !Resolved.bEvaded;
		if (bLanded)
		{
			bAnyLanded = true;
			// AND A STRIKE'S OWN ROWS ACT ON IT, BEFORE THE BURN AND THE AILMENT BELOW ARE LAID (2026-12-21): Emberpierce
			// leaves its wound, and Soul Lash tears its user's Necrosis out before it lays its own. Nothing without them.
			ActOnALandedBlow(Target, PercentThisBlow, Dealt, Resolved.bWasCritical, Delivery);
		}
		else
		{
			// RECORDED FOR THE CALLER, which lays its named curses in a loop of
			// its own after this function returns. See `BlowLandedOn`.
			EvadedLastBlow.Add(Target);
		}

		// A ROW THAT STATES `Burn=1` SETS ITS TARGET ALIGHT WHETHER OR NOT THE
		// BLOW HURT. Issue #917, settled on 2026-09-02: a skill that states an
		// ailment applies it, and only an incidental one -- from a gem, an affix
		// or an enemy modifier -- has to clear the damage threshold.
		//
		// THE `Dealt > 0` TEST THAT USED TO BE HERE IS GONE, AND THE COMMENT
		// BESIDE IT WAS WRONG TWICE OVER. It said "the burn is a share of the hit
		// that caused it", which stopped being true on 2026-08-24 when burn
		// became a flat 25 a second; and it concluded that a Support skill
		// therefore lights nothing, which was the defect rather than the design.
		// Three rows had never worked because of it: the Greataxe's Burning
		// Wrath, the Spear's Held Fast and the Wand's Hex of Cinders.
		//
		// WHETHER IT HURT IS STILL NOT ASKED. Only whether it connected.
		//
		// A NON-CRITICAL BLOW OF A HOLDER OF "Non-critical hits cannot inflict ailments" SETS NOTHING ALIGHT: burn is an
		// ailment of the table. The new-code drawbacks' slice 5, 2026-12-18 (D2-4).
		if (Params.bBurns && bLanded && CataclysmChanceRolls::HitMayInflictAilments(Self, Resolved.bWasCritical))
		{
			if (UCataclysmSkillEffects::ApplyBurn(Self, Target, Dealt,
												  /*bScalesWithInstigator=*/true,
												  /*bBurnIsDesigned=*/true,
												  /*DealtBy=*/nullptr, /*Skill=*/this))
			{
				NoteSetAlight(*Target);
			}
		}

		// AND THE AILMENT A ROW STATES, BY THE SAME RULE AS THE BURN ABOVE. Issue #2580, [N1], ruled by the owner
		// 2026-11-17: `Ailment=Necrosis` applies it outright on a landed blow. Whether the blow hurt is not asked, so a
		// Support skill dealing nothing still lays it (#917); whether it connected is (#1156).
		if (bLanded)
		{
			ApplyStatedAilmentTo(Self, Target, Resolved.DealtToHealth, Resolved.bWasCritical);
			// AND THE WAR WEAPON SKILLS' MARKS, by the same rule (slice WS1, issue #2972), with the health the target had
			// before the blow for a gated stagger, and an execute judged on what the blow left (slice WS4a).
			ApplyStatedHitMarksTo(Self, Target, HealthShareBeforeBlow);
		}

		// AND ANY RUNNING BUFF THAT REACTS TO A LANDED BLOW IS TOLD, AND WHERE.
		// The Warhammer's Groundbreaker: "for 10 seconds every blow you land
		// cracks the ground beneath what it hits". Here rather than in the Strike
		// template, because "every blow you land" includes a projectile, an aura
		// pulse and a leap. Most blows pass through here; the three that do not
		// -- a fired projectile's contact, a rack's throw with no speed, and a
		// buried weapon tearing free -- tell the buffs where they are dealt.
		// Issue #1938: until 2026-09-24 they told them nothing.
		//
		// ONLY WHEN THE BLOW CONNECTED, and until issue #1156 this line said so
		// and did not do it: it tested `Dealt > 0`, which is the figure the
		// caster sent, so an evaded swing cracked the ground exactly as a landed
		// one did. Armour stopping a blow completely still cracks it, which is
		// the change from what this comment used to claim.
		//
		// IT IS ASKED OF THE CASTER'S OWN ABILITIES, so a skill notifies the buff
		// running beside it rather than itself. Groundbreaker deals no damage of
		// its own: the Support slot's damage percent is zero, so it never reaches
		// this line through its own casting and only ever hears about other
		// skills' blows.
		if (Dealt > 0.0f && bLanded)
		{
			NoteBlowLanded(Self, Target, Target->GetActorLocation(), bFromBehind, Resolved.bWasCritical, this, UseNumber);
			// AND A BLOW FROM BEHIND THAT LANDED IS KEPT FOR THE SWING, by the same test and with the side asked before
			// the blow, for Emberpierce's skill enchantment (DEM-DAG-H-2, 2026-12-19). See `RearHitMovesBehindNextMetresStat`.
			bRearBlowLandedThisSwing = bRearBlowLandedThisSwing || bFromBehind;
		}
		// EVERY ENEMY THE SWING SENT A BLOW AT, landed or not: none of them is "the nearest other enemy" (DEM-DAG-H-2).
		StruckThisSwing.AddUnique(Target);

		// AND COUNTED FOR THE FERVOUR IT EARNS, by the same test: the blow
		// landed, and it carried damage. Issue #1515, "1 for each enemy your
		// attacks hit". Each target appears once in a call, so this is once per
		// enemy; it is paid below, after every blow has resolved.
		EnemiesHitForFervour += (bLanded && Dealt > 0.0f) ? 1 : 0;

		// THE RIDERS A LANDED BLOW CARRIES TO ITS TARGET: A SHOVE, A STUN, FORCED MOVEMENT AND A KNOCKDOWN THIS
		// CHARACTER CARRIES. In `LayTheLandedBlowsHolds` since 2026-11-17, so a fired projectile's contact reaches the
		// same code rather than a copy of it (issue #2580). The reasons for each, and their order, are written there.
		if (bLanded && LayTheLandedBlowsHolds(Self, Target, Dealt, Resolved.bWasCritical))
		{
			Pinned.Add(Target);
		}

		// AND THE CASTER'S MINIONS REPEAT THE HIT, when it holds Chorus. Last,
		// after every rider, because a repeat carries none and may kill the
		// target. Not for hits after the cast. Issue #1515.
		if (bLanded && !bHitsAfterTheCast)
		{
			UCataclysmChorus::Repeat(Self, Target, Dealt, this);
		}
	}

	// A LINE IS BOUND ONLY WHEN THE ROW ASKS FOR ONE. `OnDeath` may take three
	// values and this is the third: `Leap` buries a weapon, `SpreadDebuff`
	// passes a curse, and `Release` frees the survivors of a pinned line.
	//
	// FROM WHAT WAS ACTUALLY PINNED AND NOT FROM WHAT WAS HIT. A boss is not
	// pinned once issue #1149 is settled that way, and a target that was already
	// pinned by something else has its pin refreshed rather than joining this
	// line. Binding the hit list instead would put creatures in a line that were
	// never held in it.
	if (UCataclysmShapeParamRows::ListHolds(Params.OnDeath, TEXT("Release")))
	{
		if (UCataclysmPinnedLine::BindTogether(Pinned) > 1 && Avatar())
		{
			const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
			FCataclysmSkillVisuals::BeginHeldLine(*Avatar(), Pinned, LooksAs(), TypeItsEffectsAreDrawnAs(), MakeArrayView(&Pin, 1));
		}
	}

	// MANA ON HIT, WHICH ONLY THE BASIC ATTACK HAS. SkillSlots.csv gives the
	// Basic row 6 and every other row zero, so this is inert for the other six
	// slots rather than a special case carved out for one of them.
	//
	// PAID ONCE PER LANDED USE, NOT ONCE PER TARGET. The design states the
	// arithmetic it has to satisfy -- "returns 6 mana each time it lands. At a
	// typical 1.3 attacks per second that is about 8 mana per second" -- and 6
	// times 1.3 is 7.8, so the 6 is per swing. Paying per target would turn an
	// area basic attack into a mana engine, and the design's own reason for the
	// mechanic is that it is "income for being in a fight rather than a filler
	// action".
	//
	// ONLY WHEN SOMETHING ACTUALLY CONNECTED, which is what "lands" means. This
	// comment used to claim exactly that and the test beside it did not do it:
	// `Total` is the sum of what was SENT, so a swing every target evaded
	// returned mana to the caster. Issue #1156.
	//
	// AND A BLOW ARMOUR STOPPED DEAD STILL PAYS, which is the other half of the
	// same correction. This comment used to say such a swing "returns nothing";
	// it never did, and under the project owner's rule of 2026-09-05 it should
	// not -- armour answers whether the blow hurt, and mana on hit asks whether
	// it landed.
	//
	// `bAnyLanded` RATHER THAN A COUNT, because one connected blow out of five
	// is a hit and the slot pays per use.
	if (Total > 0.0f && bAnyLanded)
	{
		ApplyManaOnHit();
	}

	// AND THE FERVOUR EACH ENEMY THIS CALL LANDED ON EARNS. Issue #1515. Paid
	// after the blows resolve, because it prices none of them. A Consume split
	// deals one swing in two calls and each enemy is in exactly one of them, so
	// the two payments add up to one per enemy. Zero for every character
	// without the Ravager's starting node.
	if (EnemiesHitForFervour > 0)
	{
		UCataclysmFervour::GainForEnemiesHit(
			GetAbilitySystemComponentFromActorInfo(), SkillTags,
			EnemiesHitForFervour);
	}

	return Total;
}

// --------------------------------------------------------------------------
// "Your AOE skills deal 50%-75% of their damage to nearby allies as well as
// enemies". Ruled 2026-10-15, R1 to R10; see `UCataclysmAreaShareOnAllies`.
// --------------------------------------------------------------------------

float UCataclysmSkillTemplate::AreaShareOnAlliesPercent() const
{
	return UCataclysmAreaShareOnAllies::PercentHeldFor(GetAbilitySystemComponentFromActorInfo(), SkillTags);
}

float UCataclysmSkillTemplate::HitTargetsSharingWithAllies(const TArray<AActor*>& Targets, float DamagePercent,
														   const TArray<AActor*>& Allies)
{
	if (Allies.IsEmpty())
	{
		return HitTargets(Targets, DamagePercent);
	}

	// ONE ATTACK FOR THE ENEMIES AND THE ALLIES, begun on the enemies alone so the count is theirs. `HitTargets` then
	// finds it in progress and neither begins nor ends it.
	const bool bBegan = BeginAttackOn(Targets);
	const float Total = HitTargets(Targets, DamagePercent);
	ShareTheBlowWithAllies(Allies, DamagePercent >= 0.0f ? DamagePercent : GetDamagePercent());
	if (bBegan)
	{
		EndAttack();
	}
	return Total;
}

float UCataclysmSkillTemplate::HitScaledSharingWithAllies(const TArray<AActor*>& Targets,
														  const TArray<AActor*>& Consumed,
														  const TArray<AActor*>& Allies)
{
	if (Allies.IsEmpty())
	{
		return HitScaled(Targets, Consumed);
	}

	// THE ALLIES' PERCENT IS TAKEN BEFORE THE ENEMIES' BLOWS, as `HitScaled` takes its own before them, so nothing
	// those blows change can size the share differently from the swing.
	const float AllysPercent = PercentHitScaledGivesAnAlly(Consumed);
	const bool bBegan = BeginAttackOn(Targets);
	const float Total = HitScaled(Targets, Consumed);
	ShareTheBlowWithAllies(Allies, AllysPercent);
	if (bBegan)
	{
		EndAttack();
	}
	return Total;
}

float UCataclysmSkillTemplate::PercentHitScaledGivesAnAlly(const TArray<AActor*>& Consumed) const
{
	// THE SAME THREE BRANCHES AS `HitScaled`, for a target that was not consumed.
	if (Params.ScalingSource.IsEmpty()
		|| (Params.IncreasedDamagePer <= 0.0f && Params.MoreDamagePer <= 0.0f))
	{
		return ScaledDamagePercent(0.0f);
	}
	return ScaledDamagePercent(ScalingUnits(Consumed.Num(), false));
}

float UCataclysmSkillTemplate::ShareTheBlowWithAllies(const TArray<AActor*>& Allies, float DamagePercent)
{
	AActor* Self = Avatar();
	const float Share = AreaShareOnAlliesPercent();
	if (!Self || Allies.IsEmpty() || DamagePercent <= 0.0f || Share <= 0.0f)
	{
		return 0.0f;
	}

	// THE DELIVERY `HitTargets` BUILDS FOR AN ENEMY, FIELD FOR FIELD AND IN ITS ORDER (R4), so the ally's blow is
	// priced as an enemy's of the same swing would be. `TestAShareOfAPointBlankSkillsBlowOnAnAlly` in
	// `tools/tests/test_generate_datatables.py` holds the two lists of fields to each other.
	FCataclysmHitDelivery Delivery;
	Delivery.CritChancePercent = CritChancePercent;
	Delivery.NamedArmorPenetrationPercent = Params.ArmourIgnoredPercent;
	Delivery.SkillHealthCostPercent = LastHealthCostPercentOfMaximum;
	Delivery.MetresMovedBeforeBlow = LastMetresMovedBeforeUse;
	Delivery.MetresCharged = BlowMetresCharged;
	Delivery.ChargeRangeMetres = BlowChargeRangeMetres;
	Delivery.Skill = this;
	Delivery.UseNumber = UseNumber; // D1-1: as the swing's own blow, field for field (R4).
	Delivery.bOnlyRepeatsAHit = bLaterBlowOfAUse;
	Delivery.bStruckFromAPoint = StartsElsewhere();
	Delivery.StruckFromPoint = CastOrigin();
	Delivery.StruckArea = StrikingArea;
	Delivery.EnemiesStruckTogether = AttackEnemiesStruckTogether;
	Delivery.IncreasedDamageBoughtPercent = AttackIncreasedDamageBoughtPercent;
	Delivery.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	Delivery.DamageMultiplierSpent = LastNextUseMoreMultiplier;

	// AND THEN THE SHARE (R4, R5, R7): the percent, and nothing the blow carries but its damage.
	UCataclysmAreaShareOnAllies::MarkAsShare(Delivery, Share);

	float Total = 0.0f;
	for (AActor* Ally : Allies)
	{
		// THE ENEMIES' BLOWS CAME FIRST, and an ally may have died since it was found.
		//
		// AND THE GADGET A COPY IS CAST FROM IS NOT STRUCK, beside the wearer the searches leave out. Ruled 2026-10-15
		// by the coordinating session: the casting gadget is excluded. By the actor and not by its place, at all four
		// sites at once, since every share is dealt here. See `FreeRepeatCastBy`.
		if (!IsValid(Ally) || UCataclysmSkillEffects::IsDead(Ally) || Ally == FreeRepeatCastBy.Get())
		{
			continue;
		}

		// AND THE SKILL'S OWN MORE DAMAGE FROM BEHIND, as `HitTargets` gives each target before `ApplyHit`: part of
		// what the blow is worth where the ally stands, and not a rider.
		const bool bFromBehind = Params.bRearHits
			|| (StartsElsewhere() ? UCataclysmSkillEffects::IsBehindFrom(CastOrigin(), Ally)
										|| UCataclysmSkillEffects::CountsEveryHitAsFromBehind(Self)
								  : UCataclysmSkillEffects::IsBehind(Self, Ally));
		const float PercentThisBlow =
			bFromBehind && Params.MoreDamageFromBehind > 0.0f
				? DamagePercent * (1.0f + Params.MoreDamageFromBehind / 100.0f)
				: DamagePercent;

		Total += UCataclysmSkillEffects::ApplyHit(Self, Ally, PercentThisBlow, SkillTags, Delivery);
	}
	return Total;
}

// --------------------------------------------------------------------------
// "Your deployables and traps deal full damage to you if you are within their
// blast radius", the deployable half. Ruled 2026-10-19, B1 to B6; see
// `UCataclysmDeployableSelfBlast`.
// --------------------------------------------------------------------------

float UCataclysmSkillTemplate::StrikeTheWearerInItsDeployablesBlast(AActor* Wearer, float DamagePercent)
{
	if (!Wearer || Wearer != Avatar() || DamagePercent <= 0.0f)
	{
		return 0.0f;
	}

	// THE DELIVERY `HitTargets` BUILDS FOR AN ENEMY, FIELD FOR FIELD AND IN ITS ORDER (B3), as
	// `ShareTheBlowWithAllies` builds it. `TestADeployablesBlastStrikesItsWearer` in
	// `tools/tests/test_generate_datatables.py` holds the two lists of fields to each other.
	FCataclysmHitDelivery Delivery;
	Delivery.CritChancePercent = CritChancePercent;
	Delivery.NamedArmorPenetrationPercent = Params.ArmourIgnoredPercent;
	Delivery.SkillHealthCostPercent = LastHealthCostPercentOfMaximum;
	Delivery.MetresMovedBeforeBlow = LastMetresMovedBeforeUse;
	Delivery.MetresCharged = BlowMetresCharged;
	Delivery.ChargeRangeMetres = BlowChargeRangeMetres;
	Delivery.Skill = this;
	Delivery.UseNumber = UseNumber; // D1-1: as the swing's own blow, field for field (R4).
	Delivery.bOnlyRepeatsAHit = bLaterBlowOfAUse;
	Delivery.bStruckFromAPoint = bFreeRepeatHasOrigin;
	Delivery.StruckFromPoint = FreeRepeatOrigin;
	Delivery.StruckArea = StrikingArea;
	Delivery.EnemiesStruckTogether = AttackEnemiesStruckTogether;
	Delivery.IncreasedDamageBoughtPercent = AttackIncreasedDamageBoughtPercent;
	Delivery.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	Delivery.DamageMultiplierSpent = LastNextUseMoreMultiplier;

	// AND THE SKILL'S OWN MORE DAMAGE FROM BEHIND, measured from where the use was cast, as `HitTargets` gives each
	// target: part of what the blow is worth where the wearer stands. A deployable's cast always has that place; a use
	// without one is the wearer's own and strikes nothing here.
	const bool bFromBehind = Params.bRearHits
		|| (bFreeRepeatHasOrigin && UCataclysmSkillEffects::IsBehindFrom(FreeRepeatOrigin, Wearer));
	const float PercentThisBlow =
		bFromBehind && Params.MoreDamageFromBehind > 0.0f
			? DamagePercent * (1.0f + Params.MoreDamageFromBehind / 100.0f)
			: DamagePercent;

	// AND THEN THE SHARE'S MARK AT THE WHOLE OF THE FIGURE (B4): damage only, and none of the wearer's rows for a hit
	// dealt. See `UCataclysmDeployableSelfBlast::StrikeWithASkillsBlow`.
	return UCataclysmDeployableSelfBlast::StrikeWithASkillsBlow(Wearer, PercentThisBlow, SkillTags, Delivery);
}

void UCataclysmSkillTemplate::ApplyManaOnHit() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	PayManaOnHitTo(Info ? Info->AbilitySystemComponent.Get() : nullptr);
}

void UCataclysmSkillTemplate::PayManaOnHitTo(UAbilitySystemComponent* AbilitySystem) const
{
	const float Gained = GetManaOnHit();
	if (Gained <= 0.0f)
	{
		return;
	}

	if (!AbilitySystem)
	{
		return;
	}

	// NOTHING WHILE MANA ON HIT IS REMOVED. Issue #1791. "You cannot regenerate
	// mana through any means" removes it beside mana regeneration and mana
	// leech. The figure is the slot's own rather than a stat, so the pipeline
	// never multiplies it by nothing, and this asks whether a removal reaches it
	// instead. With this skill's own tags, so a removal scoped to some skills
	// would reach only those.
	if (const UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		if (Cataclysm->IsStatRemoved(FName(UCataclysmSkillSlots::ManaOnHitStat),
									 SkillTags))
		{
			return;
		}
	}

	// APPLIED DIRECTLY RATHER THAN THROUGH A GAMEPLAY EFFECT ASSET, the same way
	// UCataclysmGameplayAbility::ApplyCost spends mana, and for the same reason:
	// the magnitude comes from a generated table, so there is no authored asset
	// to carry it, and an effect built for every landed hit would allocate on
	// every swing.
	//
	// THE CLAMP IN PreAttributeChange IS WHAT STOPS IT OVERFILLING, so this does
	// not check the maximum itself.
	AbilitySystem->ApplyModToAttribute(
		UCataclysmVitalAttributeSet::GetManaAttribute(),
		EGameplayModOp::Additive, Gained);
}

bool UCataclysmSkillTemplate::StatesStunAsItsEffect() const
{
	if (Params.Effect.IsEmpty())
	{
		return false;
	}

	// COMMA SEPARATED AND TRIMMED, the same way NamedEffectTags reads it,
	// because Anathema writes `Effect=Shred, Madness` and a row could name a
	// stun beside something else.
	// `Status.Debuff.Stun`, THE ROW FROM THE DEBUFFS SHEET, and not `State.Stunned`,
	// the tag that stops a character acting. A cell naming an effect resolves
	// to the first; comparing against the second is the mistake that made the
	// guard in NamedEffectTags above do nothing for as long as it existed.
	const FGameplayTag StunStatus =
		UCataclysmSkillShapes::StatusTagFor(TEXT("Stun"));
	if (!StunStatus.IsValid())
	{
		return false;
	}

	TArray<FString> Named;
	Params.Effect.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
	for (const FString& One : Named)
	{
		if (UCataclysmSkillShapes::StatusTagFor(One.TrimStartAndEnd())
			== StunStatus)
		{
			return true;
		}
	}
	return false;
}

void UCataclysmSkillTemplate::ApplyStunTo(AActor* Self, AActor* Target,
										 float DamageDealt, bool bCritical) const
{
	// A STUN IS AN AILMENT OF THE TABLE, so a non-critical blow of a holder of "Non-critical hits cannot inflict
	// ailments" stuns nothing (D2-4; the coordinating session's Q6). The new-code drawbacks' slice 5, 2026-12-18.
	if (!CataclysmChanceRolls::HitMayInflictAilments(Self, bCritical))
	{
		return;
	}
	// NOR AN ENEMY THE ROW'S STUN DOES NOT REACH: Shockwave Leap stuns only who is beneath it, Whip Swing only the enemy it
	// hooked (2026-12-23).
	if (!StunReaches(Target))
	{
		return;
	}
	// A ROW STATING NO DURATION STUNS NOTHING, which is every row but four,
	// AND THAT IS NOT CHECKED HERE. `ApplyStun` opens with the same test, so
	// an early return beside it is a check that cannot fail: breaking it
	// changed no test result, which is how it was found. The zero passes
	// through and is refused one call further down.
	//
	// THE RULE ITSELF LIVES IN UCataclysmSkillEffects, exactly as the
	// knockback below does. This reads the duration out of the skill row and
	// hands it over; the damage threshold, the immunity window and the boss
	// exemption are all decided there, so a player skill and the Brute's
	// stomp obey one set of rules rather than two.
	UCataclysmSkillEffects::ApplyStun(Self, Target, Params.StunSeconds,
									  DamageDealt, StatesStunAsItsEffect());
}

bool UCataclysmSkillTemplate::LayTheLandedBlowsHolds(AActor* Self, AActor* Target, float Dealt, bool bCritical) const
{
	if (!IsValid(Self) || !IsValid(Target))
	{
		return false;
	}

	// ASKED ONLY FOR A BLOW THAT LANDED: every caller has already refused an evaded one, which is the rule each
	// paragraph below records (#1156).
	// KNOCKBACK IS APPLIED HERE, WHICH IS WHAT MAKES IT A RIDER. It used to
	// live inside UCataclysmStrikeSkill::SwingOnce, so only a Strike could
	// shove. Issue #626 moved it: displacement is not specific to one kind of
	// skill, and while it was a Strike parameter Shockwave Leap knocked back
	// in its prose and could not say so in its data. Every template that hits
	// anything comes through this function, so every one of them can now
	// shove.
	//
	// NOT SCALED BY THE DAMAGE DEALT, deliberately. A Support skill deals no
	// damage by design and can still push, which is what Forge Stance's
	// opposite number would be. That is the difference between this and the
	// burn above.
	//
	// BUT NOT ON A BLOW THAT WAS EVADED. Issue #1156. The project owner's
	// rule of 2026-09-05 is that an evaded attack applies nothing it carries,
	// because the hit was unsuccessful, and a shove is something the blow
	// carries. The two statements above still hold together: `bLanded` asks
	// whether the blow CONNECTED, not whether it hurt, and a skill that sends
	// no blow at all is never evaded -- so a Support skill dealing zero
	// damage still pushes exactly as before.
	//
	// AND AN IMPACT WHEN SOMETHING SOLID STOPPED THE SHOVE, for a row stating `WallImpactPercent`: the War Fist's
	// Haymaker, issue #2972. After the shove, so the target has arrived at the wall it is struck against.
	//
	// UNLESS A ROW PULLS THE TARGET TOWARD THE AIM, which comes first of all and replaces every displacement the
	// skill states: its knockback here, and its Pull, Drag and Launch in `ApplyForcedMovementTo`. Its holds and its
	// stun still apply, after the pull. Ruled by the coordinating session 2026-12-04 as a judgement for knockback and
	// launch, which no row sentence decides; for pull and drag the rows say so ("instead of at your feet", "not toward
	// you"). The row states where the enemy ends up, and a shove first would spend the target's displacement share
	// (`CataclysmDisplace`) and leave the pull shorter. THROUGH `ApplyPullFrom`, so crowd control resistance, the
	// health ceiling, displacement immunity and the share all apply as they do to every pull.
	// AND NOTHING MOVES AT ALL WHILE `bDisplacesNothing` IS SET: Hive Mind's copies of an aura (2026-12-20).
	// AND A ROW THAT GATHERS AT THE AIM COMES BEFORE THAT ONE, all the way to the point (DEM-WHP-U-2, 2026-12-21). A
	// distance of nought is the whole way (`ApplyPullFrom`).
	const float GatherCm = bDisplacesNothing ? 0.0f : GathersAtAimWithinCm();
	const float RowPullCm = bDisplacesNothing || GatherCm > 0.0f ? 0.0f : PullTowardAimCm();
	const bool bRowPulls = RowPullCm > 0.0f || GatherCm > 0.0f;
	const FVector StoodBeforeTheShove = Target->GetActorLocation();
	TGuardValue<float> ThrownInstead(ThrowsThisBlowCm, bRowPulls || bDisplacesNothing ? 0.0f : ThrowsTheNearCm(Target));
	if (GatherCm > 0.0f)
	{
		PullAndShowIt(Self, Target, AimedPointWithin(GatherCm), /*DistanceCm=*/0.0f,
											  PullRules());
	}
	else if (bRowPulls)
	{
		PullAndShowIt(Self, Target, PullTowardAimPoint(), RowPullCm, PullRules());
	}
	else if (!bDisplacesNothing && !LeavesTheKnockbackOff(Target) && ThrowsThisBlowCm <= 0.0f
			 && ApplyKnockbackTo(Self, Target))
	{
		StrikeTheWallImpact(Self, Target, &StoodBeforeTheShove);
	}
	if (!bRowPulls && ThrowsThisBlowCm <= 0.0f)
	{
		DrawItsPush(*Target, StoodBeforeTheShove);
	}

	// OR A NEAR ENEMY IS THROWN INSTEAD OF PULLED, FOR A ROW THAT SAYS SO (Beckon, 2026-12-23): toward the aim, as
	// `ApplyKnockbackTo` knocks toward it, or straight away from where the use is cast with no aim to turn to.
	if (ThrowsThisBlowCm > 0.0f)
	{
		const FVector Toward = KnockbackTowardAimDirection(Self, Target);
		const FVector Stood = Target->GetActorLocation();
		if (UCataclysmSkillEffects::ApplyKnockbackFrom(
				Self, Target, Toward.IsNearlyZero() ? CastOrigin() : Stood - Toward * 100.0f, ThrowsThisBlowCm))
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::ThrownOut, CastOrigin(), Stood, Target);
		}
	}

	// AND A BODY THE KNOCKBACK MOVED IS THROWN INTO THE ENEMIES ON ITS PATH, for a row of
	// `KnockbackThrowsIntoOthersPercentStat` (Molten Crush, DEM-HAM-H-1, 2026-12-18): after the shove and its wall impact,
	// along the path the target actually moved. Not for a row's pull, which replaced the knockback, nor for one a row left
	// where it lies (Molten Crush, DEM-HAM-H-5, 2026-12-21). Nothing with no row.
	if (!bRowPulls && !bDisplacesNothing && !LeavesTheKnockbackOff(Target))
	{
		ThrowIntoOthers(Self, Target, StoodBeforeTheShove, Dealt);
	}

	// AND A MELEE ATTACK THAT MOVES NOBODY ITSELF PULLS WHAT IT HIT NEAR ITS USER, for Overreach (`Ravager_keystone_b_kC`,
	// the owner's Ravager tree edit of 2026-12-21). Before the stun and the holds, so a pinned enemy is held where the pull
	// put it. TOWARD THE USER WHEREVER THE BLOW WAS CAST, a trap's blow and a gadget's copy included, because the sentence
	// says "of you". AN ENEMY ALREADY THAT NEAR IS LEFT ALONE, to a centimetre: a pull of nought is the whole way
	// (`ApplyPullFrom`), and one of a hair would stagger it and spend its displacement share on every swing.
	const float PullToWithinCm =
		bRowPulls || bDisplacesNothing || ThrowsThisBlowCm > 0.0f ? 0.0f : MeleePullToWithinCm();
	const float TooFarCm = static_cast<float>(FVector::Dist2D(Self->GetActorLocation(), Target->GetActorLocation()))
		- PullToWithinCm;
	if (PullToWithinCm > 0.0f && TooFarCm > 1.0f)
	{
		PullAndShowIt(Self, Target, Self->GetActorLocation(), TooFarCm, PullRules());
	}
	else if (PullToWithinCm > 0.0f)
	{
		// IT COUNTS AS MOVED FOR THE SINGULARITY'S TREE, as an enemy that stands at the end of any other pull does.
		UCataclysmSkillEffects::NoteEnemyAlreadyThere(Self, Target);
	}

	// AND SO IS A STUN. Issue #1195: four rows state a `StunSeconds` and
	// nothing read it, so no player skill in the game stunned anything.
	// They are spread over two shapes -- Shield Bash is a Strike and the
	// other three are Movement -- which is the same argument the knockback
	// above makes for sitting here.
	//
	// THE DAMAGE IS PASSED IN AND ALL FOUR ROWS IGNORE IT, because all
	// four also write `Effect=Stun` and a skill that names stunning as its
	// effect skips the damage threshold. `ApplyStun` still enforces the
	// five second immunity window and the boss exemption on every one.
	//
	// `Dealt` IS WHAT THE HIT SENT RATHER THAN WHAT LANDED, and a stated
	// stun does not read it at all -- so the figure passed here decides
	// nothing for the four designed rows and everything for an incidental
	// stun, which still has to clear the damage threshold.
	//
	// AN EVADED BLOW STUNS NOTHING. Issue #1156, decided on 2026-09-04. This
	// comment used to name that as the open question and the answer is the
	// same one the burn above got: evasion says the blow never connected, so
	// nothing it carries arrives either. A blow armour stopped dead still
	// stuns, because armour answers whether it hurt rather than whether it
	// landed.
	ApplyStunTo(Self, Target, Dealt, bCritical);

	// AND SO IS FORCED MOVEMENT, FOR THE SAME REASON KNOCKBACK IS. Nine rows
	// across the Spear, the Warhammer and the Whip state one of the five
	// verbs, spread over three different shapes, so putting it in any one
	// template would mean putting it in three.
	//
	// AFTER THE KNOCKBACK RATHER THAN BEFORE IT, which matters only for a
	// row that states both. None does today: `Knockback` and `ForcedMovement`
	// are separate columns and no designed row fills them together. If one
	// ever did, the shove would happen first and then the haul, which is the
	// order the two columns are written in.
	//
	// NOT SCALED BY THE DAMAGE DEALT, like the knockback and unlike the
	// burn. The damage is handed over only because an undesigned knockdown
	// would weigh it against the target's maximum health, and every row here
	// states a designed one.
	//
	// AND NOT ON A BLOW THAT WAS EVADED, for the reason the knockback above
	// records. A haul, a drag or a pull is something the blow carries, and an
	// evaded blow carries nothing to its target.
	const bool bPinned =
		ApplyForcedMovementTo(Self, Target, Dealt,
							  /*bDisplacementsReplaced=*/bRowPulls || bDisplacesNothing || ThrowsThisBlowCm > 0.0f);

	// AND A KNOCKDOWN THIS CHARACTER CARRIES RATHER THAN THE ROW STATING
	// ONE. Issue #45, for "Charge skills knock down enemies they hit for 1-2
	// seconds". The stat is scoped by its own `RequiredTags` to the keyword
	// the row names, so the skill's tags decide whether it applies.
	//
	// HERE AND NOT IN `ApplyForcedMovementTo`, WHICH IS WHERE IT LOOKS LIKE
	// IT BELONGS. That function returns at its first statement when the row
	// states no forced movement -- and a charge skill states none, which is
	// the entire case this row exists for. Reading the stat in there would
	// leave the enchantment doing nothing, with every test still passing.
	//
	// GUARDED BY `bLanded` FOR THE REASON ABOVE: an evaded blow carries
	// nothing to its target, and a charge that missed must not knock down.
	//
	// DESIGNED, SO IT SKIPS THE DAMAGE THRESHOLD AND NOTHING ELSE. The
	// shared stun-immunity window and boss immunity still apply, which are
	// the two guards the design paragraph on `ApplyKnockdown` actually
	// argues for. THE DESIGN TEXT SAYS "a SKILL whose stated effect is to
	// knock down" AND THIS IS AN ENCHANTMENT, so this is a ruling rather
	// than a clean reading: it is the coordinating session's call, made on
	// the grounds that the row states the effect without qualification and
	// passing false would make it false for a weak charge.
	{
		if (const UCataclysmAbilitySystemComponent* Cataclysm =
				Cast<UCataclysmAbilitySystemComponent>(
					UCataclysmTargeting::AbilitySystemOf(Self)))
		{
			const float Seconds = Cataclysm->StatForSkill(
				FName(UCataclysmSkillEffects::KnockdownSecondsStat),
				SkillTags, 0.0f);
			if (Seconds > 0.0f)
			{
				UCataclysmSkillEffects::ApplyKnockdown(
					Self, Target, Seconds, Dealt,
					/*bKnockdownIsDesigned=*/true);
			}
		}
	}

	return bPinned;
}

bool UCataclysmSkillTemplate::LayWhatALandedShotCarries(AActor* Firer, AActor* Target, float Dealt, bool bCritical,
														const TOptional<FVector>& BurstsAt) const
{
	TGuardValue<TOptional<FVector>> Bursting(ItsShotBurstsAt, BurstsAt);
	// THE HOLDS FIRST AND THE NAMED EFFECTS AFTER, the order a Strike keeps: `HitTargets` lays the first on each blow
	// and `SwingOnce` the second once the blows are dealt, so a Shred never lowers the resistance its own blow met.
	const bool bPinned = LayTheLandedBlowsHolds(Firer, Target, Dealt, bCritical);
	ApplyNamedEffectsTo(Target, /*DurationScale=*/1.0f, TOptional<bool>(bCritical));

	// AND ITS NEIGHBOURS ARE DRAWN TO IT, when the row says so: the Void Spear's Anchor (2026-12-21), "every other enemy
	// within 4 meters of that enemy is dragged to it". Once it is held, so they come to where it stays.
	if (Params.PullsNeighboursWithinCm > 0.0f && Target)
	{
		DrawTheNeighboursTo(Firer, Target, Target->GetActorLocation());
	}

	// AND THE SPEAR FLIES ON FROM IT WHEN IT DIES, WHEN A ROW SAYS SO (Anchor, 2026-12-23).
	if (Target && (bPinned || UCataclysmSkillEffects::IsDead(Target) || AtNoHealth(Target)))
	{
		SendThePinOnFrom(Firer, Target);
	}

	// AND A NAIL, WHEN THE ROW DRIVES ONE. Issue #2885, the Death Crossbow draft's C1, slice DS5: the Crossbow's Coffin
	// Nail, "the nail stays in: for every nail an enemy carries, your critical strike chance against it is 5% higher, up
	// to 4 nails, and they stay until 4 seconds pass without a new one". Last, after the blow it rode in on: the shot
	// that drives a nail was settled before it, so its own chance had none of it. In the firer's name, whose later blows
	// it raises. The row's `EffectDuration` is the nails' hold; nothing for a row stating no `CritChanceAgainst`.
	if (Params.CritChanceAgainst > 0.0f)
	{
		UCataclysmCoffinNails::DriveInto(Target, Firer, Params.CritChanceAgainst, Params.CritChanceAgainstMax,
										 Params.EffectDuration);
		if (IsValid(Target))
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Nailed, Target->GetActorLocation(), CastOrigin(), Target);
		}
	}
	return bPinned;
}

int32 UCataclysmSkillTemplate::DrawTheNeighboursTo(AActor* Puller, const AActor* Struck, const FVector& Where) const
{
	if (!Puller || Params.PullsNeighboursWithinCm <= 0.0f)
	{
		return 0;
	}

	int32 Pulled = 0;
	TArray<AActor*> Neighbours = UCataclysmTargeting::FindEnemiesInSphere(
		Puller->GetWorld(), Puller, Where, Params.PullsNeighboursWithinCm * AreaOfEffectMultiplier());
	Neighbours.RemoveAll([Struck](const AActor* Near) { return Near == Struck; });
	FCataclysmPullRules Rules;
	Rules.EndsAgainst = Struck;
	Rules.bCatchesOthers = Neighbours.Num() > 1;
	for (AActor* Near : Neighbours)
	{
		if (PullAndShowIt(Puller, Near, Where, Params.ForcedMovementDistanceCm, Rules))
		{
			++Pulled;
		}
	}
	return Pulled;
}

float UCataclysmSkillTemplate::PayHitFervourFor(AActor* Firer, float& StatedPaidThisUse) const
{
	if (Params.HitFervour <= 0.0f || !IsValid(Firer))
	{
		// The ordinary case: every skill but Soul Lance states none.
		return 0.0f;
	}

	// WHAT THIS CONTACT OFFERS: the row's figure, or what is left under the row's cap a cast, in the row's own figures. A
	// cap of nought or less is none. See the header for why the cap counts what was offered and not what arrived.
	float Offered = Params.HitFervour;
	if (Params.HitFervourPerCast > 0.0f)
	{
		Offered = FMath::Min(Offered, Params.HitFervourPerCast - StatedPaidThisUse);
	}
	if (Offered <= 0.0f)
	{
		return 0.0f;
	}
	StatedPaidThisUse += Offered;

	// THROUGH THE ONE WRITE EVERY ROW'S STATED FERVOUR TAKES (`UCataclysmFervour::GainStated`, N6's): scaled by how fast
	// the class resource generates, and clamped at what may be held.
	return UCataclysmFervour::GainStated(UCataclysmTargeting::AbilitySystemOf(Firer), Offered);
}

namespace
{
	/** `By`'s running buffs that lay an ailment with every blow, each with its ailment. */
	TArray<TPair<const UCataclysmSelfBuffSkill*, const FCataclysmAilmentKind*>> BuffsLayingWithEveryBlowOf(const AActor* By)
	{
		TArray<TPair<const UCataclysmSelfBuffSkill*, const FCataclysmAilmentKind*>> Laying;
		const UAbilitySystemComponent* const Theirs = UCataclysmTargeting::AbilitySystemOf(By);
		if (!Theirs)
		{
			return Laying;
		}
		for (const FGameplayAbilitySpec& Spec : Theirs->GetActivatableAbilities())
		{
			// ACTIVE, the test `NoteBlowLanded` tells the buffs by.
			const UCataclysmSelfBuffSkill* const Buff =
				Spec.IsActive() ? Cast<const UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
			if (const FCataclysmAilmentKind* const Kind = Buff ? Buff->AilmentOfEveryBlow() : nullptr)
			{
				Laying.Emplace(Buff, Kind);
			}
		}
		return Laying;
	}
}

int32 UCataclysmSkillTemplate::AilmentsABlowLays(const AActor* By, bool bBurns, const FString& Stated)
{
	const FCataclysmAilmentKind* const Burn = bBurns ? UCataclysmAilments::KindNamed(TEXT("Burn")) : nullptr;
	const FCataclysmAilmentKind* const Own = Stated.IsEmpty() ? nullptr : UCataclysmAilments::KindNamedInASkillRow(Stated);
	int32 Lays = (Burn ? UCataclysmAilments::BitOf(*Burn) : 0) | (Own ? UCataclysmAilments::BitOf(*Own) : 0);
	for (const TPair<const UCataclysmSelfBuffSkill*, const FCataclysmAilmentKind*>& Each : BuffsLayingWithEveryBlowOf(By))
	{
		Lays |= UCataclysmAilments::BitOf(*Each.Value);
	}
	return Lays;
}

float UCataclysmSkillTemplate::EveryBlowChanceOf(const AActor* By, const FCataclysmAilmentKind& Kind)
{
	float Chance = 0.0f;
	for (const TPair<const UCataclysmSelfBuffSkill*, const FCataclysmAilmentKind*>& Each : BuffsLayingWithEveryBlowOf(By))
	{
		Chance += Each.Value == &Kind ? Each.Key->ParamsNow().AilmentChancePercent : 0.0f;
	}
	return Chance;
}

bool UCataclysmSkillTemplate::ApplyStatedAilmentTo(AActor* Self, AActor* Target, float DealtToHealth, bool bCritical,
												  const UCataclysmSkillTemplate* InTheBlowOf) const
{
	// "Non-critical hits cannot inflict ailments" (D2-4). The new-code drawbacks' slice 5, 2026-12-18.
	if (!CataclysmChanceRolls::HitMayInflictAilments(Self, bCritical))
	{
		return false;
	}
	if (Params.Ailment.IsEmpty() || !IsValid(Self) || !IsValid(Target))
	{
		return false;
	}

	// A NAME NO AILMENT HAS IS SAID OUT LOUD AND APPLIES NOTHING. The generator refuses one, so a name arriving here
	// means the table was edited in the editor rather than generated.
	const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Params.Ailment);
	if (!Kind)
	{
		UE_LOG(LogCataclysm, Warning, TEXT("'%s' states Ailment=%s, which names no ailment, so it applies nothing."),
			   *SkillName, *Params.Ailment);
		return false;
	}

	// THE SKILL GOES WITH IT, so every tick names this skill (issue #41, slice 4) and the applier's damage over time
	// stats are asked with its tags. NO DAMAGE TYPE IS HANDED OVER: the ticks are met as the instigator's, as an ailment a gear chance rolled
	// is, which is `RollOnLandedBlow`'s call.
	// A STATED BLEED STILL NEEDS HEALTH: "bleed should be the only ailment that doesn't apply against energy shield" (the
	// owner, 2026-11-26). Every other stated ailment applies whether or not the blow hurt, as before. `DealtToHealth`
	// below nought means the caller has no blow's figure, and the target's shield answers.
	if (UCataclysmAilments::IsBleed(*Kind) && !UCataclysmAilments::BlowCanCarryABleed(Target, DealtToHealth))
	{
		return false;
	}
	// AT THE ROW'S CHANCE, 100 where it states none, WITH THE CHARACTER'S OWN ADDED, and a buff's that lays the same
	// ailment with every blow. A buff laying it with another skill's blow asks the character's own with THAT skill's tags.
	const UCataclysmSkillTemplate& Striking = InTheBlowOf ? *InTheBlowOf : *this;
	FCataclysmStatedAilment Stated;
	Stated.ChancePercent = Params.AilmentChancePercent + (InTheBlowOf ? 0.0f : EveryBlowChanceOf(Self, *Kind));
	Stated.Magnitude = Params.AilmentMagnitude;
	Stated.SkillTags = &Striking.SkillTags;
	Stated.SkillHealthCostPercent = Striking.LastHealthCostPercentOfMaximum;
	Stated.bCritical = bCritical;
	Stated.Skill = this;
	return UCataclysmAilments::LayStated(Self, Target, *Kind, Stated);
}

bool UCataclysmSkillTemplate::StatedAilmentChanceLands(float ChancePercent, const AActor* HitOf)
{
	if (ChancePercent >= 100.0f)
	{
		return true;
	}
	// DRAWN TWICE, THE HIGHER KEPT, for a blow of a holder of "Chance rolls on your hits are made twice and the worse
	// result kept" (D2-5): the ailment lands when the draw is below the chance. The new-code drawbacks' slice 5.
	const float Pinned = CVarCataclysmSkillAilmentRoll.GetValueOnAnyThread();
	return CataclysmChanceRolls::WorseOfTwo(HitOf, Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f))
		< ChancePercent;
}

float UCataclysmSkillTemplate::HealthShareOf(const AActor* Who)
{
	return CataclysmSkillTemplateHealth::ShareOf(Who);
}

void UCataclysmSkillTemplate::ApplyStatedHitMarksTo(AActor* Self, AActor* Target, float HealthShareBeforeBlow) const
{
	if (!IsValid(Self) || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target))
	{
		return;
	}
	using EKind = UCataclysmAbilitySystemComponent::EPlacedStackKind;
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target));
	if (Theirs)
	{
		// ONE KEY A SKILL, so two skills each remove their own share and a second blow of one skill refreshes its own.
		if (Params.ArmourRemovedPercent > 0.0f && Params.ArmourRemovedSeconds > 0.0f)
		{
			Theirs->ReceivePlacedStack(FName(*(SkillName + TEXT("_ArmourRemoved"))), Params.ArmourRemovedPercent,
									   Params.ArmourRemovedSeconds, Params.ArmourRemovedCap, EKind::ArmourRemoved);
		}
		if (Params.DamageTakenIncreasedPercent > 0.0f && Params.DamageTakenIncreasedSeconds > 0.0f)
		{
			Theirs->ReceivePlacedStack(FName(*(SkillName + TEXT("_DamageTaken"))), Params.DamageTakenIncreasedPercent,
									   Params.DamageTakenIncreasedSeconds, /*Cap=*/1, EKind::DamageTaken);
		}
	}
	// THE STAGGER, GATED WHEN THE ROW SAYS SO (slice WS4a, `StaggerAbovePercent`): only a target whose health was strictly
	// above the gate before the blow. A caller with no figure from before the blow (below nought) has the target's share
	// asked now, which for a blow already landed is the share it left.
	if (Params.StaggerSeconds > 0.0f)
	{
		const float Share = Params.StaggerAbovePercent > 0.0f
			? (HealthShareBeforeBlow >= 0.0f ? HealthShareBeforeBlow : CataclysmSkillTemplateHealth::ShareOf(Target))
			: -1.0f;
		if (Params.StaggerAbovePercent <= 0.0f || Share > Params.StaggerAbovePercent)
		{
			UCataclysmSkillEffects::ApplyStagger(Self, Target, Params.StaggerSeconds);
		}
	}

	// AND THE SILENCE A ROW STATES (`SilenceSeconds`, the Void Wand's Silence and Step Between, 2026-12-21): "cannot
	// use any ability but its basic attack. Bosses too." Crowd-control resistance shortens it and a second one
	// refreshes it, as for every silence.
	if (Params.SilenceSeconds > 0.0f)
	{
		UCataclysmSilence::ApplySilence(Self, Target, Params.SilenceSeconds);
	}

	// AND THE FEAR (`FearSeconds`, the Void Wand's Dread Whisper, the same day): away from where the use is cast, which
	// is its user's own place unless a gadget's copy has another, as a pull draws there. `ApplyFear` refuses a boss and
	// an enemy inside the 5 seconds that stun, knockdown and fear share.
	if (Params.FearSeconds > 0.0f)
	{
		// OR TOWARD IT, FOR A ROW THAT TURNS THE FEAR ROUND (Dread Whisper, 2026-12-23): toward the user, who may walk on, unless
		// the copy was cast from a place of its own.
		const bool bDraws = FromWornRows(FearDrawsToItsUserStat) > 0.0f;
		UCataclysmFear::ApplyFear(Self, Target, Params.FearSeconds, CastOrigin(), bDraws,
								  bDraws && !bFreeRepeatHasOrigin ? Self : nullptr);
	}

	// AND THE EXECUTE, JUDGED ON WHAT THE BLOW LEFT (slice WS4a, `KillsBelowPercent`): the War Greatsword's Executioner's
	// Arc, "Enemies below 5% HP are instantly killed". LAST, so nothing above is laid on a creature it has killed.
	// `KillIfLeftBelow` kills only when the last blow on the target's record is `Self`'s, the target is alive and strictly
	// below the share, and `CanBeExecuted` allows it: never a Boss or a Cataclysm Boss (reading 9, ruled 2026-11-28,
	// "Bosses are exempt, as they are from stun"), and nothing that takes no damage.
	if (Params.KillsBelowPercent > 0.0f && Theirs)
	{
		// AND ONE KILLED THIS WAY NEAR ENOUGH IS EATEN BY A MAW: "because your hit killed it" (2026-12-22).
		const FCataclysmEatenIfItDies Eaten(
			Theirs,
			UCataclysmEating::WouldEat(Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)), Target)
				? Self : nullptr);
		const float Left = Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		const FVector Fell = Target->GetActorLocation();
		if (Theirs->KillIfLeftBelow(Self, Params.KillsBelowPercent))
		{
			DrawAsEaten(*Target);
			PassTheHealthLeftOn(Self, Target, Fell, Left);
		}
	}
}

const TCHAR* UCataclysmSkillTemplate::KillBelowPassesHealthWithinMetresStat =
	TEXT("kill_below_passes_health_within_metres");
const TCHAR* UCataclysmSkillTemplate::FearDrawsToItsUserStat = TEXT("fear_draws_to_its_user");

void UCataclysmSkillTemplate::LengthenedByADeath(float Seconds, float MostSeconds)
{
	// EACH ACTIVATION ITS OWN COUNT, which `CommitAndBegin` starts.
	const float Adds = FMath::Min(Seconds, MostSeconds - SecondsAddedByDeaths);
	if (Adds > KINDA_SMALL_NUMBER)
	{
		SecondsAddedByDeaths += Adds;
		LengthenWhatIsLeft(Adds);
	}
}

void UCataclysmSkillTemplate::PassTheHealthLeftOn(AActor* Self, const AActor* Killed, const FVector& Where, float Health) const
{
	const float WithinCm = FromWornRows(KillBelowPassesHealthWithinMetresStat) * 100.0f;
	if (WithinCm <= 0.0f || Health <= 0.0f)
	{
		return;
	}
	for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Where, WithinCm))
	{
		if (Near == Killed || !IsValid(Near) || UCataclysmSkillEffects::IsDead(Near))
		{
			continue;
		}
		// SHOWN BEFORE IT IS DEALT, while the next one is still there.
		DrawItsOwnEffects(ECataclysmVisualMoment::HandedOn, Where, Near->GetActorLocation(), Near);
		FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::NotAHit(FName(*SkillName));
		Delivery.Skill = this;
		UCataclysmSkillEffects::ApplyDirectDamage(Self, Near, Health, Delivery);
		return;
	}
}

int32 UCataclysmSkillTemplate::CashInOwnAilmentsAround(const FVector& Centre)
{
	AilmentsCashedIn = 0;
	DamageCashedIn = 0.0f;
	CashedInAt.Reset();
	AActor* Self = Avatar();
	if (!Self || Params.CashInRadiusCm <= 0.0f)
	{
		return 0;
	}

	// THE THREE THE SENTENCE NAMES, BY THE TAGS THEIR OWN AILMENT ROWS GRANT. Issue #2885, the Death draft's N15: "every
	// Poison, Bleed and Necrosis you have laid". Not a burn, a disease or a splinter. Read from `UCataclysmAilments` so
	// the tag is the one an application grants, not a second spelling of it.
	static const TCHAR* const CashedInByName[] = {TEXT("Poison"), TEXT("Bleed"), TEXT("Necrosis")};
	TArray<FGameplayTag> CashedInTags;
	for (const TCHAR* const AilmentName : CashedInByName)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(AilmentName);
		const FGameplayTag Granted = Kind
			? FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false)
			: FGameplayTag();
		if (Granted.IsValid())
		{
			CashedInTags.Add(Granted);
		}
	}

	// GROWN BY AREA OF EFFECT, ruled 2026-12-23 in place of slice DS4's judgement: every enemy in this circle is dealt its
	// ailments at once. THOUGH QUIETUS HAS NO AREA TAG, which would make its one blow an area hit. Every enemy in it, with no
	// limit on how many, as the precedent's "on nearby enemies" has none.
	// WHAT IT ALL TOOK IS KEPT, for a row that deals a share of it to the enemy struck (Quietus's skill enchantment,
	// DTH-FST-U-1, 2026-12-21): each enemy's health and energy shield before its ailments are cashed in, less what it has
	// after. So no damage past an enemy's last point is counted, and an enemy the cash-in killed and removed counts for all it
	// had.
	const auto HealthAndShieldOf = [](const AActor* Who) -> float
	{
		const UAbilitySystemComponent* Its = IsValid(Who) ? UCataclysmTargeting::AbilitySystemOf(Who) : nullptr;
		return Its ? FMath::Max(0.0f, Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()))
				+ FMath::Max(0.0f, Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute()))
				   : 0.0f;
	};
	for (AActor* Ailing : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Centre,
																 Params.CashInRadiusCm * AreaOfEffectMultiplier()))
	{
		const float Had = HealthAndShieldOf(Ailing);
		const FVector Stood = FCataclysmBodySlide::SeenAt(*Ailing);
		const int32 Before = AilmentsCashedIn;
		for (const FGameplayTag& Granting : CashedInTags)
		{
			AilmentsCashedIn += UCataclysmSkillEffects::DealRemainingDamageOverTime(
				Self, Ailing, /*Percent=*/100.0f, Granting, /*bEndEach=*/true);
		}
		DamageCashedIn += FMath::Max(0.0f, Had - HealthAndShieldOf(Ailing));
		if (AilmentsCashedIn > Before)
		{
			CashedInAt.Emplace(Ailing, Stood);
		}
	}

	if (AilmentsCashedIn > 0)
	{
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' cashed in %d of its caster's ailments."), *SkillName, AilmentsCashedIn);
	}
	return AilmentsCashedIn;
}

float UCataclysmSkillTemplate::DrawDamageRoll() const
{
	const float Least = FMath::Max(0.0f, Params.DamageRollMin);
	const float Most = FMath::Max(Least, Params.DamageRollMax);
	const float Pinned = CVarCataclysmSkillDamageRoll.GetValueOnAnyThread();
	if (Pinned >= 0.0f)
	{
		return FMath::Lerp(Least, Most, FMath::Clamp(Pinned, 0.0f, 1.0f));
	}
	// UNIFORM, which is what the row's two numbers say and nothing more: no weighting toward the middle and no rule
	// against repeating the last draw. See `docs/DECISIONS.md`, 2026-11-17.
	return FMath::FRandRange(Least, Most);
}

bool UCataclysmSkillTemplate::DrawsARandomBuff() const
{
	return Params.Effect.TrimStartAndEnd().Equals(RandomBuffEffect, ESearchCase::IgnoreCase);
}

bool UCataclysmSkillTemplate::ApplyKnockbackTo(AActor* Self, AActor* Target) const
{
	// THE RULE ITSELF LIVES IN UCataclysmSkillEffects, and this reads its own
	// distance out of the skill row and hands it over. It used to hold the whole
	// body -- the direction, the halving and the swept move -- and that made
	// displacement something only a player skill could do. An enemy attack is
	// C++ on the creature rather than a skill template, so the Brute's Stomp and
	// the Abyssal Warden's Stampede had no way to reach any of it. Issue #625
	// moved it out; there is one definition of a shove and both directions use it.
	//
	// AWAY FROM WHERE THE USE IS CAST, ruled 2026-10-14: a gadget's copy shoves away from the gadget.
	//
	// AND WHETHER SOMETHING SOLID STOPPED IT SHORT, which the War Fist's Haymaker strikes on (issue #2972). Asked of the
	// one displacement body, which alone knows the distance it was asked to cover.
	bool bStoppedShort = false;

	// AND A WAVE KNOCKS ASIDE FROM ITS LINE: Cinder Rush's, DEM-FST-M-4, 2026-12-13. Away from the line's nearest point,
	// or square to the line for an enemy standing on it. A push aside reports no wall, so a wave strikes no wall impact.
	if (bKnocksAsideFromALine && Params.KnockbackCm > 0.0f && IsValid(Target))
	{
		const FVector At = Target->GetActorLocation();
		FVector Side = At - FMath::ClosestPointOnSegment(At, KnockAsideLineFrom, KnockAsideLineTo);
		Side.Z = 0.0f;
		const float OffTheLine = Side.Size();
		if (Side.SizeSquared() < 1.0f)
		{
			const FVector Along = (KnockAsideLineTo - KnockAsideLineFrom).GetSafeNormal2D();
			Side = FVector(-Along.Y, Along.X, 0.0f);
		}
		// AND FAR ENOUGH TO CLEAR A CHARGE'S LANE, for a charge (the owner, 2026-12-13): the two capsules side by side and
		// `LaneClearanceCm` between, less how far off the line the enemy already stands, when that is further than the
		// row's push. Through the same push, so crowd control resistance and the displacement share still shorten it.
		float PushCm = Params.KnockbackCm;
		if (bKnockAsideClearsTheLane)
		{
			const ACharacter* Mine = Cast<ACharacter>(Self);
			const ACharacter* Theirs = Cast<ACharacter>(Target);
			const float Radii = (Mine && Mine->GetCapsuleComponent() ? Mine->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f)
				+ (Theirs && Theirs->GetCapsuleComponent() ? Theirs->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f);
			PushCm = FMath::Max(PushCm, Radii + LaneClearanceCm - OffTheLine);
		}
		UCataclysmSkillEffects::ApplyPushAside(Self, Target, Side, PushCm);
		return false;
	}

	if (bFreeRepeatHasOrigin)
	{
		UCataclysmSkillEffects::ApplyKnockbackFrom(Self, Target, FreeRepeatOrigin, Params.KnockbackCm, &bStoppedShort);
		return bStoppedShort;
	}

	// TOWARD THE AIM, for a row of `KnockbackTowardAimDegreesStat` (Haymaker, WAR-FST-H-4, approved 2026-12-14): pushed
	// away from a point one metre behind the target along the chosen direction, through the same shove, so a target that
	// cannot be knocked back is still not moved (ruled) and a wall still stops it short.
	if (IsValid(Target) && Params.KnockbackCm > 0.0f)
	{
		const FVector Toward = KnockbackTowardAimDirection(Self, Target);
		if (!Toward.IsNearlyZero())
		{
			UCataclysmSkillEffects::ApplyKnockbackFrom(Self, Target, Target->GetActorLocation() - Toward * 100.0f,
													   Params.KnockbackCm, &bStoppedShort);
			return bStoppedShort;
		}
	}
	// AWAY FROM WHERE THE USE IS CAST: the player, or the body it starts from (`StartsFrom`).
	UCataclysmSkillEffects::ApplyKnockbackFrom(Self, Target, CastOrigin(), Params.KnockbackCm, &bStoppedShort);
	return bStoppedShort;
}

void UCataclysmSkillTemplate::DrawItsPush(const AActor& Pushed, const FVector& Stood) const
{
	const FVector Stands = Pushed.GetActorLocation();
	const double WayCm = FVector::Dist2D(Stood, Stands);
	if (WayCm <= SeenAsDraggedCm || !Avatar() || !FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Pushed))
	{
		return;
	}
	FCataclysmVisualPlace Place;
	// FROM WHERE IT IS SEEN, which is not where it stood when it was on the way already.
	Place.At = FCataclysmBodySlide::OffsetNow(&Pushed).IsZero() ? Stood : FCataclysmBodySlide::SeenAt(Pushed);
	Place.Toward = Stands;
	Place.Body = &Pushed;
	Place.bFromADevice = CastingDevice() != nullptr;
	Place.Seconds = FMath::Max(FCataclysmBodySlide::SecondsUntilSeenAt(&Pushed, Stands), FCataclysmBodySlide::LeastSeconds);
	FCataclysmSkillVisuals::Play(Avatar(), LooksAs(), ECataclysmVisualMoment::Pushed, TypeItsEffectsAreDrawnAs(), Place);
}

float UCataclysmSkillTemplate::StrikeTheWallImpact(AActor* Self, AActor* Target, const FVector* StoodAt) const
{
	if (Params.WallImpactPercent <= 0.0f || !IsValid(Self) || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target))
	{
		return 0.0f;
	}

	// AN ORDINARY HIT OF THE CASTER'S WITH THE SKILL'S TAGS, at the row's per cent of weapon damage, as
	// `UCataclysmMovementSkill::HitWhatThePathCrossed` deals its path hit: through `ApplyHit` and not `HitTargets`, so
	// the impact carries nothing the row states. Through `HitTargets` it would knock the target back again, into the
	// same wall, and strike a second impact. It names the skill and takes the skill's own critical strike chance.
	FCataclysmHitDelivery ImpactDelivery;
	ImpactDelivery.CritChancePercent = CritChancePercent;
	ImpactDelivery.Skill = this;
	ImpactDelivery.UseNumber = UseNumber; // D1-1: this use's blow.
	const float Sent = UCataclysmSkillEffects::ApplyHit(Self, Target, Params.WallImpactPercent, SkillTags,
														ImpactDelivery);
	++WallImpactsStruck;
	if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::AtTheWall))
	{
		// BACK THE WAY IT CAME, AND WHEN ITS BODY IS SEEN TO ARRIVE THERE. One that stood at the wall already strikes it at once.
		const FVector At = Target->GetActorLocation();
		const double WayCm = StoodAt ? FVector::Dist2D(*StoodAt, At) : 0.0;
		const FVector Back = (WayCm > 1.0 ? *StoodAt : CastOrigin()) - At;
		const FVector Toward = At + Back.GetSafeNormal2D() * 100.0;
		if (const float Until = FCataclysmBodySlide::SecondsUntilSeenAt(Target, At); Until > 0.0f)
		{
			ShowLater(Until, [this, At, Toward, Its = TWeakObjectPtr<AActor>(Target)]()
			{
				DrawItsOwnEffects(ECataclysmVisualMoment::AtTheWall, At, Toward, Its.Get());
			});
		}
		else
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::AtTheWall, At, Toward, Target);
		}
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' knocked %s into something solid, for an impact of %.0f%% weapon damage."),
		   *SkillName, *GetNameSafe(Target), Params.WallImpactPercent);
	return Sent;
}

// ==========================================================================
// Molten Crush throws what it knocks back into others: DEM-HAM-H-1
// ==========================================================================

const TCHAR* UCataclysmSkillTemplate::KnockbackThrowsIntoOthersPercentStat = TEXT("knockback_throws_into_others_percent");

float UCataclysmSkillTemplate::ThrowsIntoOthersPercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Molten Crush's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(KnockbackThrowsIntoOthersPercentStat), SkillTags, 0.0f))
				: 0.0f;
}

void UCataclysmSkillTemplate::KeepThrownIntoOthersForThisUse() const
{
	// ONE RECORD A USE: a blow of a new use starts it empty, so an enemy struck by last use's chain can be struck by
	// this one's.
	if (ThrownIntoUseNumber != UseNumber)
	{
		ThrownIntoThisUse.Reset();
		ThrownIntoUseNumber = UseNumber;
	}
}

bool UCataclysmSkillTemplate::WasThrownIntoThisUse(const AActor* Enemy) const
{
	return Enemy && ThrownIntoThisUse.Contains(Enemy);
}

void UCataclysmSkillTemplate::NoteThrownIntoOthersTargets(const TArray<AActor*>& Targets) const
{
	if ((Params.KnockbackCm <= 0.0f && FromWornRows(StrikeThrowsTheNearMetresStat) <= 0.0f)
		|| ThrowsIntoOthersPercent() <= 0.0f)
	{
		return;
	}
	KeepThrownIntoOthersForThisUse();
	for (const AActor* Each : Targets)
	{
		if (Each)
		{
			ThrownIntoThisUse.Add(Each);
		}
	}
}

TArray<AActor*> UCataclysmSkillTemplate::EnemiesAMoveLandedOn(const AActor* Self, const AActor* Mover, const FVector& From,
															  TArray<FVector>* OutStruckFrom)
{
	TArray<AActor*> Landed;
	if (OutStruckFrom)
	{
		OutStruckFrom->Reset();
	}
	const UWorld* World = Mover ? Mover->GetWorld() : nullptr;
	if (!World || !Self)
	{
		return Landed;
	}

	// THE PATH IT ACTUALLY MOVED, along the floor, from where it stood to where it stands: a shove a wall or a body cut
	// short, or the five-second halving shortened, lands on nothing past where it stopped.
	const FVector Now = Mover->GetActorLocation();
	FVector Path = Now - From;
	Path.Z = 0.0f;
	const float Length = static_cast<float>(Path.Size());
	if (Length < 1.0f)
	{
		return Landed;
	}
	const FVector Along = Path / Length;
	const FVector Start(From.X, From.Y, Now.Z);
	const float MoverRadius = UCataclysmTargeting::BodyRadiusOf(Mover);

	// SEARCHED ROUND THE MIDDLE OF THE PATH, wide enough for any body touching it, and each one then measured exactly.
	constexpr float WidestOtherBodyCm = 500.0f;
	const float SearchCm = Length * 0.5f + MoverRadius + WidestOtherBodyCm + ThrownTouchToleranceCm;
	// EACH FOUND ONE WITH HOW FAR ALONG THE PATH THE MOVER'S MIDDLE WAS AS THE TWO FIRST TOUCHED.
	TArray<TPair<float, AActor*>> Found;
	for (AActor* Other :
		 UCataclysmTargeting::FindEnemiesInSphere(World, Self, Start + Along * (Length * 0.5f), SearchCm))
	{
		if (Other == Mover || !IsValid(Other) || UCataclysmSkillEffects::IsDead(Other))
		{
			continue;
		}
		FVector Offset = Other->GetActorLocation() - Start;
		Offset.Z = 0.0f;
		// AHEAD OF WHERE IT BEGAN: a body moving away from another does not land on it.
		const float Ahead = static_cast<float>(FVector::DotProduct(Offset, Along));
		if (Ahead <= 0.0f)
		{
			continue;
		}
		const float Apart = static_cast<float>((Offset - Along * FMath::Min(Ahead, Length)).Size());
		const float Touching = MoverRadius + UCataclysmTargeting::BodyRadiusOf(Other) + ThrownTouchToleranceCm;
		if (Apart <= Touching)
		{
			// WHERE THEY FIRST MET: back along the path from the point nearest its middle by what the bodies' reach leaves
			// of the side gap, never before the start nor past the end.
			const float Sideways = static_cast<float>((Offset - Along * Ahead).Size());
			const float Back = FMath::Sqrt(FMath::Max(0.0f, Touching * Touching - Sideways * Sideways));
			Found.Emplace(FMath::Clamp(Ahead - Back, 0.0f, Length), Other);
		}
	}
	Found.Sort([](const TPair<float, AActor*>& A, const TPair<float, AActor*>& B) { return A.Key < B.Key; });
	for (const TPair<float, AActor*>& Each : Found)
	{
		Landed.Add(Each.Value);
		if (OutStruckFrom)
		{
			OutStruckFrom->Add(Start + Along * Each.Key);
		}
	}
	return Landed;
}

void UCataclysmSkillTemplate::ThrowIntoOthers(AActor* Self, AActor* Thrown, const FVector& ThrownFrom, float Sent) const
{
	const float Percent = ThrowsIntoOthersPercent();
	if (Percent <= 0.0f || KnockbackOfThisBlowCm() <= 0.0f || Sent <= 0.0f || !IsValid(Self) || !IsValid(Thrown))
	{
		return;
	}
	KeepThrownIntoOthersForThisUse();
	ThrownIntoThisUse.Add(Thrown);

	// "TAKES 50% OF THE HIT": that share of what the shoving blow SENT, before its target's mitigation, and each body
	// struck then meets its own defences (a judgement of the proposal, accepted 2026-12-18). The caster's hit, naming the
	// skill, through `ApplyDirectDamage`, so the figure is not priced by the caster's modifiers a second time. IT ROLLS NO
	// CRITICAL STRIKE OF ITS OWN, being a share of a blow that has rolled one; and it does not burn, which the sentence
	// does not say (both judgements of the building session and the proposal).
	const float ChainedHit = Sent * Percent / 100.0f;
	LastThrowingBlowSent = Sent;
	LastThrownIntoOthersHit = ChainedHit;
	FCataclysmHitDelivery Delivery;
	Delivery.Skill = this;
	Delivery.UseNumber = UseNumber;
	Delivery.bCannotCriticallyStrike = true;
	UCataclysmAbilitySystemComponent* Striker =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());

	// BREADTH FIRST, each moved body followed in the order it was moved. A body is followed only once it has moved.
	struct FThrownBody
	{
		TWeakObjectPtr<AActor> Body;
		FVector From;
	};
	TArray<FThrownBody> Moved;
	Moved.Add(FThrownBody{Thrown, ThrownFrom});
	// A BOUND ON THE CHAIN, counted by strikes and not by the record, so a chain stops however the record answers.
	int32 StruckByThisChain = 0;
	for (int32 Index = 0; Index < Moved.Num(); ++Index)
	{
		AActor* Mover = Moved[Index].Body.Get();
		const FVector MoverFrom = Moved[Index].From;
		if (!IsValid(Mover))
		{
			continue;
		}
		TArray<FVector> StruckFrom;
		const TArray<AActor*> LandedOn = EnemiesAMoveLandedOn(Self, Mover, MoverFrom, &StruckFrom);
		for (int32 Each = 0; Each < LandedOn.Num(); ++Each)
		{
			AActor* Other = LandedOn[Each];
			// ONCE PER TARGET PER USE.
			if (WasThrownIntoThisUse(Other))
			{
				continue;
			}
			if (StruckByThisChain >= MostThrownIntoOthersPerUse)
			{
				return;
			}
			ThrownIntoThisUse.Add(Other);
			// "EACH OF YOUR SKILLS HITS AT MOST ONE ENEMY PER USE" (D1-1) holds for the chain as for the blow.
			if (Striker && UseNumber > 0 && !Striker->MayStrikeInThisUse(UseNumber, Other, SkillTags))
			{
				continue;
			}
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, ChainedHit, Delivery);
			// AND WHERE THE TWO MET (2026-12-23): out of the one struck, the way the thrown one came.
			// WHEN THE THROWN BODY IS SEEN TO GET THERE, as the crack in a wall waits for it.
			const float Until = FCataclysmBodySlide::SecondsUntilSeenAt(Mover, StruckFrom[Each]);
			const auto Meet = [this, By = TWeakObjectPtr<AActor>(Self), Met = TWeakObjectPtr<AActor>(Other), From = StruckFrom[Each],
							   Stood = Other->GetActorLocation()]()
			{
				if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::ThrownInto))
				{
					const FVector Way = (Stood - From).GetSafeNormal2D();
					DrawItsOwnEffects(ECataclysmVisualMoment::ThrownInto, From, From + Way * SeenPastTheMeetingCm, Met.Get());
				}
				else if (By.IsValid())
				{
					FCataclysmSkillVisuals::PlayForAnyStrike(By.Get(), ECataclysmVisualMoment::StruckAgain, Stood, From, 0.0f, Met.Get(),
															 TypeItsEffectsAreDrawnAs());
				}
			};
			if (Until > 0.0f)
			{
				ShowLater(Until, Meet);
			}
			else
			{
				Meet();
			}
			++ThrownIntoOthersStruck;
			++StruckByThisChain;
			UE_LOG(LogCataclysm, Verbose, TEXT("'%s' threw %s into %s for %.0f."), *SkillName, *GetNameSafe(Mover),
				   *GetNameSafe(Other), ChainedHit);
			if (UCataclysmSkillEffects::IsDead(Other))
			{
				continue;
			}
			// "AND IS KNOCKED BACK AS WELL", by the skill's own distance, away from the body that landed on it, from where
			// that body stood as the two met. Through the one knockback every shove goes through, so immunity, resistance
			// and the five-second halving all apply.
			const FVector OtherFrom = Other->GetActorLocation();
			if (UCataclysmSkillEffects::ApplyKnockbackFrom(Self, Other, StruckFrom[Each], KnockbackOfThisBlowCm()))
			{
				// AND ITS BODY STANDS UNTIL IT IS STRUCK.
				FCataclysmBodySlide::Wait(Other, Until);
				Moved.Add(FThrownBody{Other, OtherFrom});
			}
		}
	}
}

// ==========================================================================
// Extinction puts every fire out into one enemy: DEM-SW-U-5
// ==========================================================================

const TCHAR* UCataclysmSkillTemplate::ConsumedIntoOneEnemyStat = TEXT("consumed_into_one_enemy");

bool UCataclysmSkillTemplate::PutsConsumedIntoOneEnemy() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Extinction's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(ConsumedIntoOneEnemyStat), SkillTags, 0.0f) > 0.0f;
}

AActor* UCataclysmSkillTemplate::ConsumedEnemyToHitAlone(const TArray<AActor*>& Consumed) const
{
	// "THE BURNING ENEMY WITH THE MOST HEALTH": its current health, not its maximum. TIES TO THE NEAREST to where the use
	// is cast from, a judgement of the proposal.
	const FVector From = CastOrigin();
	AActor* Chosen = nullptr;
	float ChosenHealth = 0.0f;
	double ChosenApart = 0.0;
	for (AActor* Each : Consumed)
	{
		const UAbilitySystemComponent* Its = IsValid(Each) ? UCataclysmTargeting::AbilitySystemOf(Each) : nullptr;
		if (!Its || UCataclysmSkillEffects::IsDead(Each))
		{
			continue;
		}
		const float Health = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		const double Apart = FVector::DistSquared(Each->GetActorLocation(), From);
		const bool bTied = Chosen && FMath::IsNearlyEqual(Health, ChosenHealth);
		const bool bMoreHealth = Health > ChosenHealth;
		if (!Chosen || (bTied ? Apart < ChosenApart : bMoreHealth))
		{
			Chosen = Each;
			ChosenHealth = Health;
			ChosenApart = Apart;
		}
	}
	return Chosen;
}

bool UCataclysmSkillTemplate::ForcedMovementNames(const TCHAR* Verb) const
{
	return UCataclysmShapeParamRows::ListHolds(ParamsNow().ForcedMovement, Verb);
}

bool UCataclysmSkillTemplate::PullsBeforeItStrikes() const
{
	// THE SENTENCES THAT NAME THE DRAG BEFORE THE BLOW: "is dragged to that point, struck ..." (No Way Out, Fallen Moon and
	// Snatch, `PullsToLandingPoint=1`), and "is dragged to your feet for 400% weapon damage" (Collapse, The Gathering, Last
	// Toll, Pandemonium and Snare Line: a strike whose Pull goes the whole way to where the use is cast from).
	const FCataclysmSkillShapeParams Now = ParamsNow();
	if (!ForcedMovementNames(TEXT("Pull")))
	{
		return false;
	}
	return Now.bPullsToLandingPoint
		|| (Shape() == ECataclysmSkillShape::Strike && Now.ForcedMovementDistanceCm <= 0.0f && !Now.bPullsToFarthest
			&& Now.PullsNeighboursWithinCm <= 0.0f);
}

FCataclysmPullRules UCataclysmSkillTemplate::PullRules() const
{
	FCataclysmPullRules Rules;
	Rules.bCatchesOthers = AttackEnemiesStruckTogether > 1;
	return Rules;
}

float UCataclysmSkillTemplate::FromWornRows(const TCHAR* Stat) const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(Stat), SkillTags, 0.0f)) : 0.0f;
}

float UCataclysmSkillTemplate::AreaFromWornRowsCm(const TCHAR* Stat) const
{
	return FCataclysmRowAreas::GrownCm(FName(Stat), FromWornRows(Stat) * 100.0f, *this);
}

FCataclysmHitDelivery UCataclysmSkillTemplate::LaterBlowOfThisUse(bool bWithWhatItBought) const
{
	FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::Area();
	Delivery.CritChancePercent = CritChancePercent;
	Delivery.SkillHealthCostPercent = LastHealthCostPercentOfMaximum;
	Delivery.IncreasedDamageBoughtPercent = bWithWhatItBought ? BoughtByTheLastStrike : 0.0f;
	Delivery.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	Delivery.DamageMultiplierSpent = LastNextUseMoreMultiplier;
	Delivery.bStruckFromAPoint = StartsElsewhere();
	Delivery.StruckFromPoint = CastOrigin();
	Delivery.Skill = this;
	Delivery.UseNumber = UseNumber;
	Delivery.CastBy = FreeRepeatCastBy;
	return Delivery;
}

TArray<AActor*> UCataclysmSkillTemplate::DragToward(const FVector& Toward, float WithinCm, float MostCm,
													bool bBeforeTheStrike,
													TFunctionRef<bool(const AActor*)> LeavesOut,
													bool bOutsideTheHalving) const
{
	return DragTowardFor(Avatar(), Toward, WithinCm, MostCm, bBeforeTheStrike, LeavesOut, bOutsideTheHalving,
						 [this](const FVector& Stood, AActor& One)
	{
		if (FVector::Dist2D(Stood, One.GetActorLocation()) > SeenAsDraggedCm)
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Dragged, Stood, One.GetActorLocation(), &One);
		}
	});
}

TArray<AActor*> UCataclysmSkillTemplate::DragTowardFor(AActor* Self, const FVector& Toward, float WithinCm, float MostCm,
													   bool bBeforeTheStrike,
													   TFunctionRef<bool(const AActor*)> LeavesOut,
													   bool bOutsideTheHalving,
													   TFunctionRef<void(const FVector& Stood, AActor& One)> Moved)
{
	TArray<AActor*> Dragged;
	if (!Self || WithinCm <= 0.0f)
	{
		return Dragged;
	}
	Dragged = UCataclysmTargeting::FindEnemiesInSphere(Self->GetWorld(), Self, Toward, WithinCm);
	Dragged.RemoveAll([&LeavesOut](const AActor* Each) { return !IsValid(Each) || LeavesOut(Each); });

	FCataclysmPullRules Rules;
	Rules.bStaysAPull = bBeforeTheStrike;
	Rules.bOutsideTheHalving = bOutsideTheHalving;
	Rules.bCatchesOthers = Dragged.Num() > 1;
	for (AActor* Each : Dragged)
	{
		// A PULL CAN KILL, through what the Singularity's tree makes a move deal, so each is asked again.
		if (IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each))
		{
			const FVector Stood = Each->GetActorLocation();
			UCataclysmSkillEffects::ApplyPullFrom(Self, Each, Toward, MostCm, Rules);
			if (IsValid(Each))
			{
				Moved(Stood, *Each);
			}
		}
	}
	return Dragged;
}

const TCHAR* UCataclysmSkillTemplate::GroundDrawsMetresPerSecondStat = TEXT("ground_draws_metres_per_second");
const TCHAR* UCataclysmSkillTemplate::StrikeOwnGroundWidensMetresStat = TEXT("strike_own_ground_widens_metres");
const TCHAR* UCataclysmSkillTemplate::StrikeOwnGroundWidestMetresStat = TEXT("strike_own_ground_widest_metres");
const TCHAR* UCataclysmSkillTemplate::GroundFollowsAimStat = TEXT("ground_follows_aim_metres_per_second");
const TCHAR* UCataclysmSkillTemplate::GroundClosesWithinMetresStat = TEXT("ground_closes_within_metres");
const TCHAR* UCataclysmSkillTemplate::GroundClosesPercentStat = TEXT("ground_closes_percent");
const TCHAR* UCataclysmSkillTemplate::PinFliesOnWithinMetresStat = TEXT("pin_flies_on_within_metres");
const TCHAR* UCataclysmSkillTemplate::PinFliesOnTimesStat = TEXT("pin_flies_on_times");
const TCHAR* UCataclysmSkillTemplate::StrikeThrowsTheNearWithinMetresStat = TEXT("strike_throws_the_near_within_metres");
const TCHAR* UCataclysmSkillTemplate::StrikeThrowsTheNearMetresStat = TEXT("strike_throws_the_near_metres");
const TCHAR* UCataclysmSkillTemplate::PullsToWhereItBurstsStat = TEXT("pulls_to_where_it_bursts");
const TCHAR* UCataclysmSkillTemplate::PullsToItsUserStat = TEXT("pulls_to_its_user");
const TCHAR* UCataclysmSkillTemplate::LeavesAHoleSecondsStat = TEXT("leaves_a_hole_seconds");
const TCHAR* UCataclysmSkillTemplate::HoleDrawsWithinMetresStat = TEXT("hole_draws_within_metres");
const TCHAR* UCataclysmSkillTemplate::HoleDrawsMetresPerSecondStat = TEXT("hole_draws_metres_per_second");

float UCataclysmSkillTemplate::OwnGroundWidensToCm(const FVector& Start, const FVector& End, float LaidCm) const
{
	const float EachUseCm = AreaFromWornRowsCm(StrikeOwnGroundWidensMetresStat);
	const float WidestCm = AreaFromWornRowsCm(StrikeOwnGroundWidestMetresStat);
	if (EachUseCm <= 0.0f || WidestCm <= 0.0f || !Params.LeavesGround())
	{
		return 0.0f;
	}
	const ACataclysmGroundZone* const Earlier = ACataclysmGroundZone::LiveZoneToMergeInto(
		Avatar(), MergeKeyFor(OwnGroundSource), Start, End, LayingForOneCast.Get());
	if (!Earlier)
	{
		return 0.0f;
	}
	return FMath::Max3(Earlier->RadiusCm, FMath::Min(Earlier->RadiusCm + EachUseCm, WidestCm),
					   LaidCm * ACataclysmGroundZone::RadiusScaleAfterMerges(Earlier->MergesTaken + 1));
}

float UCataclysmSkillTemplate::ThrowsTheNearCm(const AActor* Target) const
{
	const float WithinCm = FromWornRows(StrikeThrowsTheNearWithinMetresStat) * 100.0f;
	// TO ITS NEAR EDGE, as a strike from the player's own body reaches.
	return Target && WithinCm > 0.0f
			&& FVector::Dist2D(CastOrigin(), Target->GetActorLocation()) - UCataclysmTargeting::BodyRadiusOf(Target) <= WithinCm
		? FromWornRows(StrikeThrowsTheNearMetresStat) * 100.0f
		: 0.0f;
}

namespace
{
	/** A spear that holds an enemy and flies on when that enemy dies: `UCataclysmSkillTemplate::PinFliesOnWithinMetresStat`. */
	struct FPinThatFliesOn
	{
		TWeakObjectPtr<AActor> Thrower;
		TWeakObjectPtr<AActor> Held;
		FVector At = FVector::ZeroVector;
		float WithinCm = 0.0f;
		float Seconds = 0.0f;
		int32 Left = 0;
		/** As what it is drawn. */
		FName LooksAs;
		FName Type;

		/** The spear out of the dead one, over to the next, and in that one (2027-01-01). */
		void ShowItFliesTo(AActor& By, AActor& Next, const FVector& From) const
		{
			FCataclysmVisualPlace Place;
			Place.At = From;
			Place.Toward = Next.GetActorLocation();
			Place.Body = &Next;
			FCataclysmSkillVisuals::Play(&By, LooksAs, ECataclysmVisualMoment::TornFree, Type, Place);
			if (FCataclysmSkillVisuals::HasFor(LooksAs, ECataclysmVisualMoment::Pinned))
			{
				const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
				FCataclysmSkillVisuals::BeginWound(By, Next, LooksAs, Type, From, MakeArrayView(&Pin, 1), ECataclysmVisualMoment::Pinned);
			}
		}

		/** False once it holds nobody and flies on no more. */
		bool FliesOnAfterADeath()
		{
			AActor* const By = Thrower.Get();
			// ONLY FROM ONE SEEN DEAD: one that is no more, without a death seen, was taken away and not killed.
			const AActor* const Now = Held.Get(/*bEvenIfPendingKill=*/true);
			if (Now && !UCataclysmSkillEffects::IsDead(Now) && !UCataclysmSkillTemplate::AtNoHealth(Now))
			{
				At = Now->GetActorLocation();
				return By && UCataclysmSkillEffects::IsPinned(Now);
			}
			if (!Now || !By || Left <= 0 || UCataclysmSkillEffects::IsDead(By))
			{
				return false;
			}
			--Left;
			for (AActor* Next : UCataclysmTargeting::FindEnemiesInSphere(By->GetWorld(), By, At, WithinCm))
			{
				if (IsValid(Next) && Next != Now && !UCataclysmSkillEffects::IsDead(Next)
					&& !UCataclysmSkillTemplate::AtNoHealth(Next) && UCataclysmSkillEffects::ApplyPin(By, Next, Seconds))
				{
					ShowItFliesTo(*By, *Next, At);
					Held = Next;
					At = Next->GetActorLocation();
					return true;
				}
			}
			return false;
		}
	};
}

void UCataclysmSkillTemplate::SendThePinOnFrom(AActor* Self, AActor* Held) const
{
	UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(Self);
	UWorld* World = Self ? Self->GetWorld() : nullptr;
	const TSharedRef<FPinThatFliesOn> Pin = MakeShared<FPinThatFliesOn>();
	Pin->WithinCm = FromWornRows(PinFliesOnWithinMetresStat) * 100.0f;
	Pin->Left = FMath::RoundToInt(FromWornRows(PinFliesOnTimesStat));
	Pin->Seconds = Params.ForcedMovementDuration;
	if (!Mine || !World || !Held || Pin->WithinCm <= 0.0f || Pin->Left <= 0)
	{
		return;
	}
	Pin->Thrower = Self;
	Pin->Held = Held;
	Pin->At = Held->GetActorLocation();
	Pin->LooksAs = LooksAs();
	Pin->Type = TypeItsEffectsAreDrawnAs();
	constexpr float AskedEverySeconds = 0.05f;
	FCataclysmUntilOver::Ask(*Mine, *World, AskedEverySeconds, [Pin]() { return Pin->FliesOnAfterADeath(); });
}

ACataclysmGroundZone* UCataclysmSkillTemplate::LeaveAHoleAt(const FVector& Where) const
{
	// `SpawnPull` REFUSES A FIGURE OF NOUGHT, which is what each is with no row.
	AActor* const Self = Avatar();
	ACataclysmGroundZone* const Hole = ACataclysmGroundZone::SpawnPull(Self, Where, AreaFromWornRowsCm(HoleDrawsWithinMetresStat),
										   FromWornRows(LeavesAHoleSecondsStat),
										   FromWornRows(HoleDrawsMetresPerSecondStat) * 100.0f, /*bSeen=*/true);
	// SHOWN AS THE SKILL'S OWN HOLE, and with what runs from everybody it draws (Collapse), for a skill that has both.
	if (Hole && Self && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::LeftBehind)
		&& FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::HoldsAPlace))
	{
		TArray<TWeakObjectPtr<UObject>> Shown =
			FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::LeftBehind, Hole->GetActorLocation(), Hole->RadiusCm);
		Shown.Append(FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::HoldsAPlace, Hole->GetActorLocation(), Hole->RadiusCm));
		Hole->ShowAs(MoveTemp(Shown));
	}
	return Hole;
}

TOptional<FVector> UCataclysmSkillTemplate::PullToTheStrongestFirst(const FVector& Centre, const TArray<AActor*>& Caught)
{
	AActor* Self = Avatar();
	AActor* const Heaviest = Self ? UCataclysmEnemyMoves::HeaviestNear(Self, Centre) : nullptr;
	// "WHEN A PULL CATCHES ONLY THAT ENEMY, IT MOVES AS USUAL", and the strike is made as usual too.
	const bool bCatchesAnother =
		Caught.ContainsByPredicate([Heaviest](const AActor* Each) { return IsValid(Each) && Each != Heaviest; });
	if (!Heaviest || !bCatchesAnother)
	{
		return TOptional<FVector>();
	}
	FCataclysmPullRules Rules;
	Rules.bStaysAPull = true;
	Rules.bCatchesOthers = true;
	const FVector There = Heaviest->GetActorLocation();
	for (AActor* Each : Caught)
	{
		PullAndShowIt(Self, Each, Centre, ParamsNow().ForcedMovementDistanceCm, Rules);
	}
	bPulledFirst = true;
	return There;
}

bool UCataclysmSkillTemplate::ApplyForcedMovementTo(AActor* Self, AActor* Target,
													float DamageDealt, bool bDisplacementsReplaced) const
{
	// THE VERBS AS THE PLAYER'S ROWS GIVE THEM NOW (issue #3098), asked once: a rack's shot lands after its use ended,
	// when `Params` holds the last use's rebuild, and a row gained since is what decides.
	const FString Verbs = ParamsNow().ForcedMovement;
	if (Verbs.IsEmpty() || !IsValid(Self) || !IsValid(Target))
	{
		return false;
	}
	const auto Names = [&Verbs](const TCHAR* Verb)
	{
		return UCataclysmShapeParamRows::ListHolds(Verbs, Verb);
	};

	// THE DISPLACEMENTS FIRST. A target that is going to be both moved and held
	// must be moved before it is held, or the hold applies where the target is
	// about to stop being. The Whip's The Gathering is the row that does both:
	// "haul every enemy you catch into a burning heap at your feet ... and they
	// cannot rise for 2 seconds."
	// SKIPPED WHEN A ROW'S PULL TOWARD A POINT HAS ALREADY MOVED THE TARGET ON THIS BLOW (`LayTheLandedBlowsHolds`):
	// the row's pull replaces this Pull or Drag and the Launch below. The holds further down still apply.
	// AND NOT WHEN A ROW MOVES THE USER TOWARD WHAT WAS STRUCK INSTEAD (Soul Lash's skill enchantment, DTH-WHP-H-2,
	// 2026-12-14): see `bLeavesItsPullOut`.
	// AND NOT ON AN ENEMY A ROW HAS ALREADY PUT WHERE THE USE MEANS IT TO BE (Soul Herd's skill enchantment,
	// DTH-WHP-M-1, 2026-12-14): see `StaysWhereARowPutIt`.
	// AND NOT THE ENEMY ITS NEIGHBOURS ARE DRAWN TO, for a row stating `PullsNeighboursWithin`: its Pull is theirs.
	if (!bDisplacementsReplaced && !bLeavesItsPullOut && !bPulledFirst && !StaysWhereARowPutIt(Target)
		&& Params.PullsNeighboursWithinCm <= 0.0f && (Names(TEXT("Pull")) || Names(TEXT("Drag"))))
	{
		// WHETHER INVERSION OF THE SINGULARITY'S TREE LEAVES IT A PULL (2026-12-22): "except when a skill pulls before it
		// strikes", and a Drag, which takes the enemy along with its user and pulls nobody.
		FCataclysmPullRules Rules = PullRules();
		Rules.bStaysAPull = PullsBeforeItStrikes();
		Rules.bCarriedAlong = Names(TEXT("Drag"));

		// TWO ROWS OF THE VOID'S ENCHANTMENTS SAY WHERE FIRST (2026-12-23), before every point the skill has of its own.
		// DARK STAR'S, TO THE MIDDLE OF ITS BURST, the whole way (`PullsToWhereItBurstsStat`). SET ONLY FOR A BURST THAT PULLS
		// THERE, so a star thrown with the row keeps it when the row is taken off before it bursts.
		if (ItsShotBurstsAt.IsSet())
		{
			PullAndShowIt(Self, Target, ItsShotBurstsAt.GetValue(), /*DistanceCm=*/0.0f, Rules);
		}
		// AND SNATCH'S, TO WHERE THE USE IS CAST FROM (`PullsToItsUserStat`).
		else if (Params.bPullsToLandingPoint && FromWornRows(PullsToItsUserStat) > 0.0f)
		{
			PullAndShowIt(Self, Target, CastOrigin(), Params.ForcedMovementDistanceCm, Rules);
		}
		// TO THE POINT THIS USE NAMED, before every other (`PullsThisUseToward`: the Void Spear's Vanishing Point,
		// 2026-12-21). THE ENEMY PASSES THE USER'S OWN BODY on the way: it stands between when the enemy is on its far side.
		else if (PullsThisUseToward.IsSet())
		{
			UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Target->GetRootComponent());
			const bool bIgnoredAlready = Body && Body->GetMoveIgnoreActors().Contains(Self);
			if (Body)
			{
				Body->IgnoreActorWhenMoving(Self, true);
			}
			PullAndShowIt(Self, Target, PullsThisUseToward.GetValue(),
												  Params.ForcedMovementDistanceCm, Rules);
			if (Body && !bIgnoredAlready)
			{
				Body->IgnoreActorWhenMoving(Self, false);
			}
		}
		// TOWARD THE POINT IT LANDED AT, for a row stating `PullsToLandingPoint=1` (the Void Staff's No Way Out and the
		// Void Warhammer's Fallen Moon, 2026-12-21). ASKED FIRST, so a gadget's copy of such a skill heaps its catch where
		// the copy lands and not at the gadget.
		//
		// OTHERWISE TOWARD WHERE THE USE IS CAST, ruled 2026-10-14: a gadget's copy hauls its catch to the gadget, and a use
		// that starts from a minion hauls it to the minion (Gathering Dark, 2026-12-21).
		else if (Params.bPullsToLandingPoint)
		{
			PullAndShowIt(Self, Target, PullTowardAimPoint(),
												  Params.ForcedMovementDistanceCm, Rules);
		}
		else
		{
			ACataclysmCharacterBase* const Carried =
				bCarriesPastOtherBodies ? Cast<ACataclysmCharacterBase>(Target) : nullptr;
			if (Carried)
			{
				Carried->SetMovesThroughHostiles(true);
			}
			// WHOM A RUN CARRIES ON LIES AHEAD OF THE RUNNER, at the spear's point (ruled 2026-12-24), and passes the runner's own body on the way.
			// EVERY OTHER DRAG ends at its user's feet, against their body.
			const FVector LaidDownAt = bCarriesPastOtherBodies ? WhereTheRunLaysDown(*Target) : CastOrigin();
			UPrimitiveComponent* const Body =
				LaidDownAt.Equals(CastOrigin()) ? nullptr : Cast<UPrimitiveComponent>(Target->GetRootComponent());
			const bool bIgnoredAlready = Body && Body->GetMoveIgnoreActors().Contains(Self);
			if (Body)
			{
				Body->IgnoreActorWhenMoving(Self, true);
			}
			PullAndShowIt(Self, Target, LaidDownAt,
												  Params.ForcedMovementDistanceCm, Rules);
			if (Body && !bIgnoredAlready)
			{
				Body->IgnoreActorWhenMoving(Self, false);
			}
			if (Carried)
			{
				Carried->SetMovesThroughHostiles(false);
				// AND BESIDE ANY BODY IT ENDED INSIDE OF, at the nearest place that has room: a free place stays as it is.
				FVector Room = Carried->GetActorLocation();
				if (Carried->GetWorld()->FindTeleportSpot(Carried, Room, Carried->GetActorRotation())
					&& !Room.Equals(Carried->GetActorLocation()) && UCataclysmMovement::IsOnGround(Carried->GetWorld(), Room))
				{
					Carried->SetActorLocation(Room, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
					if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Carried))
					{
						Creature->NoteDisplaced();
					}
				}
			}
		}
	}

	if (!bDisplacementsReplaced && Names(TEXT("Launch")))
	{
		if (UCataclysmSkillEffects::ApplyLaunch(Self, Target, Params.ForcedMovementDistanceCm)
			&& ACataclysmTerrain::KindFromCell(Params.Terrain) == ECataclysmTerrainKind::Wall)
		{
			ThrownByThisBlow.AddUnique(Target);
		}
	}

	// THEN THE HOLDS. A knockdown is checked against all three anti-stun-lock
	// rules inside `ApplyKnockdown` and a pin against none of them; the reasoning
	// for that difference is on `UCataclysmSkillEffects::ApplyPin` and the
	// question is open as issue #1149.
	if (Names(TEXT("Knockdown")))
	{
		UCataclysmSkillEffects::ApplyKnockdown(
			Self, Target, Params.ForcedMovementDuration, DamageDealt,
			/*bKnockdownIsDesigned=*/true);
	}

	// AND NO PIN ON AN ENEMY A ROW TEARS THE WEAPON OUT OF INSTEAD (Impale's skill enchantment, DEM-SPR-H-4, 2026-12-21): see
	// `LeavesThePinOff`.
	if (!Names(TEXT("Pin")) || LeavesThePinOff(Target))
	{
		return false;
	}

	// THE MAGNITUDE ON A PINNING ROW IS WHAT THE TARGET TAKES WHILE HELD, and
	// only the Spear's Impale states one: "while a target is pinned it takes 30%
	// more damage from every source". `EffectMagnitude` is the column that
	// carries the size of an applied effect, and a pin is one, so no new
	// parameter was needed. A pinning row that states no magnitude simply holds.
	return UCataclysmSkillEffects::ApplyPin(Self, Target,
											Params.ForcedMovementDuration,
											Params.EffectMagnitude);
}

float UCataclysmSkillTemplate::AreaOfEffectMultiplier() const
{
	// A HUNDRED MEANS UNCHANGED, which is what the design gives area of effect
	// and the three damage over time stats: "They are percentages of whatever
	// the skill or the effect itself does, so their baseline is 100% rather than
	// zero." AsMultiplierForSkill is the same reading those three use.
	//
	// THIS SKILL'S OWN TAGS, RATHER THAN A PLAIN ATTRIBUTE READ. Issue #943. The
	// attribute holds area of effect worked out with no skill in hand, so a
	// modifier naming a required tag is missing from it, and the Saboteur node
	// "+15% area of effect for traps per point" widened nothing at all. Passing
	// the tags is what makes it widen a trap and leave every other skill alone.
	const UAbilitySystemComponent* Source = GetAbilitySystemComponentFromActorInfo();
	const float Multiplier = UCataclysmSkillEffects::AsMultiplierForSkill(
		Source, UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(),
		FName(UCataclysmItemModifiers::AreaOfEffectStat), SkillTags);

	// AND PYRE'S, FOR A USE THAT SPENT FERVOUR, IN THE SAME BUCKET OF INCREASES. The Death finish slice A (2026-11-26):
	// "Skills that spend Fervour have +1% increased Area of Effect per point for every 5 Fervour they spend", every whole
	// five of what this use spent in all (`FervourSpentByThisUse`: an Ultimate's 50 among it). The figure above is the
	// area's base times one plus its increases, times its more multipliers; one plus the increases is swapped for one plus
	// the increases and Pyre's, so Pyre adds to the increases as any increased area does and is not a multiplier of its
	// own.
	// AND A FREE START'S RADIUS SHARE (the War weapon skills' slice WS1, issue #2972): Colossus's Earthquake, its area
	// scaled by the Fervour held. 1 for every other use, so nothing else moves.
	const float Share = bFreeRepeat ? FMath::Max(0.0f, FreeRepeatRadiusShare) : 1.0f;
	const UCataclysmAbilitySystemComponent* Mine = Cast<const UCataclysmAbilitySystemComponent>(Source);
	const float Fives = FMath::FloorToFloat(FMath::Max(0.0f, FervourSpentByThisUse) / 5.0f);
	if (!Mine || Fives <= 0.0f)
	{
		return Multiplier * Share;
	}
	const float PerFive = Mine->StatForSkill(FName(AreaPerFiveFervourSpentStat), SkillTags, 0.0f);
	const float Increases = Mine->IncreasesForStat(FName(UCataclysmItemModifiers::AreaOfEffectStat), SkillTags);
	if (PerFive <= 0.0f || 1.0f + Increases <= 0.0f)
	{
		return Multiplier * Share;
	}
	return Multiplier * (1.0f + Increases + PerFive * Fives / 100.0f) / (1.0f + Increases) * Share;
}

const TCHAR* UCataclysmSkillTemplate::MeleeReachMetresStat =
	TEXT("melee_reach_metres");

const TCHAR* UCataclysmSkillTemplate::MeleeReachCentimetresStat =
	TEXT("melee_reach_centimetres");

const TCHAR* UCataclysmSkillTemplate::SkillDurationStat = TEXT("skill_duration");
const TCHAR* UCataclysmSkillTemplate::BuffDurationStat = TEXT("buff_duration");

float UCataclysmSkillTemplate::OwnDurationMultiplier(bool bIsBuff) const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Mine)
	{
		return 1.0f;
	}
	// ONE BUCKET OF INCREASES, the project's rule for increases to one figure:
	// a buff lengthened by both stats is lengthened by their sum, not by one
	// multiplied into the other.
	float Increases = Mine->IncreasesForStat(FName(SkillDurationStat), SkillTags);
	if (bIsBuff)
	{
		Increases += Mine->IncreasesForStat(FName(BuffDurationStat), SkillTags);
	}
	return FMath::Max(0.0f, 1.0f + Increases);
}

const TCHAR* UCataclysmSkillTemplate::SkillRangeStat = TEXT("skill_range");
const TCHAR* UCataclysmSkillTemplate::ProjectileSpeedStat = TEXT("projectile_speed");

namespace
{
	/**
	 * The caster's increases to one stat, asked with a skill's tags, or nought
	 * when the skill has no owner yet. GetCurrentActorInfo rather than
	 * GetAbilitySystemComponentFromActorInfo, which ensures on missing actor
	 * information; this one ensures only on the class default object, which is
	 * never given to a character.
	 */
	float OwnersIncreasesFor(const UCataclysmSkillTemplate& Skill, const TCHAR* Stat)
	{
		const FGameplayAbilityActorInfo* Info = Skill.GetCurrentActorInfo();
		const UCataclysmAbilitySystemComponent* Mine = Info
			? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
			: nullptr;
		return Mine ? Mine->IncreasesForStat(FName(Stat), Skill.SkillTags) : 0.0f;
	}
}

float UCataclysmSkillTemplate::ScaledRangeCm() const
{
	return Params.RangeCm
		* FMath::Max(0.0f, 1.0f + OwnersIncreasesFor(*this, SkillRangeStat));
}

float UCataclysmSkillTemplate::ScaledProjectileSpeed() const
{
	// INCREASED AND REDUCED IN ONE BUCKET, the shape Path of Exile's
	// "increased Projectile Speed" and "reduced Projectile Speed" share, and the
	// project's rule for increases to one figure.
	return Params.SpeedCmPerSecond
		* FMath::Max(0.1f, 1.0f + OwnersIncreasesFor(*this, ProjectileSpeedStat));
}

const TCHAR* UCataclysmSkillTemplate::PullTowardAimMetresStat = TEXT("pull_toward_aim_metres");
const TCHAR* UCataclysmSkillTemplate::TrapThrownMetresStat = TEXT("trap_thrown_metres");
const TCHAR* UCataclysmSkillTemplate::BuffGroundThrownMetresStat = TEXT("buff_ground_thrown_metres");

float UCataclysmSkillTemplate::BuffGroundThrownCm() const
{
	// ASKED WITH THE SKILL'S TAGS, as `TrapThrownCm` asks its stat, so a row scoped to Smoke Bomb's tags reaches that
	// skill alone. NEVER BELOW NOUGHT: nought or less is ground at the feet.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(BuffGroundThrownMetresStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Metres) * 100.0f;
}

float UCataclysmSkillTemplate::TrapThrownCm() const
{
	// ASKED WITH THE SKILL'S TAGS, as `PullTowardAimCm` asks its stat, so a row scoped to Proximity Mine's tags reaches
	// that skill alone. NEVER BELOW NOUGHT: nought or less is a trap at the feet.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(TrapThrownMetresStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Metres) * 100.0f;
}

const TCHAR* UCataclysmSkillTemplate::TrapWornRearmSecondsStat = TEXT("trap_worn_rearm_seconds");
const TCHAR* UCataclysmSkillTemplate::TerrainWallRingMetresStat = TEXT("terrain_wall_ring_metres");

float UCataclysmSkillTemplate::WallRingCm() const
{
	// ONLY FOR A ROW THAT RAISES A WALL: a ring is a wall's other shape, and nothing else has one.
	if (ACataclysmTerrain::KindFromCell(Params.Terrain) != ECataclysmTerrainKind::Wall)
	{
		return 0.0f;
	}
	// ASKED WITH THE SKILL'S TAGS, as `TrapWornRearmSeconds` asks, so a row scoped to Upthrust's tags reaches it alone.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(TerrainWallRingMetresStat), SkillTags, 0.0f))
							  : 0.0f;
	return Metres * 100.0f * AreaOfEffectMultiplier();
}

const TCHAR* UCataclysmSkillTemplate::WallBendsIntoHalfRingMetresStat = TEXT("wall_bends_into_half_ring_metres");

float UCataclysmSkillTemplate::WallHalfRingLengthCm() const
{
	// ONLY FOR A ROW THAT RAISES A WALL, as `WallRingCm`.
	if (ACataclysmTerrain::KindFromCell(Params.Terrain) != ECataclysmTerrainKind::Wall)
	{
		return 0.0f;
	}
	// ASKED WITH THE SKILL'S TAGS, so a row scoped to Shield Wall's tags reaches it alone.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(WallBendsIntoHalfRingMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

float UCataclysmSkillTemplate::TrapWornRearmSeconds() const
{
	// ASKED WITH THE SKILL'S TAGS, as `TrapThrownCm` asks its stat, so a row scoped to Snare Line's tags reaches that
	// skill alone. NEVER BELOW NOUGHT: nought or less is a trap that is placed.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(TrapWornRearmSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

const TCHAR* UCataclysmSkillTemplate::TrapCutsEachForSecondsStat = TEXT("trap_cuts_each_for_seconds");

float UCataclysmSkillTemplate::TrapCutsEachForSeconds() const
{
	// ASKED WITH THE SKILL'S TAGS, as `TrapWornRearmSeconds` asks, so a row scoped to Gut Wire's tags reaches it alone.
	// NEVER BELOW NOUGHT: nought or less is a trap its first enemy uses up.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(TrapCutsEachForSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

float UCataclysmSkillTemplate::PullTowardAimCm() const
{
	// `GetCurrentActorInfo`, for the reason `OwnersIncreasesFor` gives. ASKED WITH THE SKILL'S TAGS, as
	// `UCataclysmProjectileSkill::BouncesWithRows` asks `projectile_bounces`, so a row scoped to one skill's weapon,
	// damage type and slot reaches that skill alone. NEVER BELOW NOUGHT: no row can turn the pull into a push.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(PullTowardAimMetresStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Metres) * 100.0f;
}

const TCHAR* UCataclysmSkillTemplate::GathersAtAimWithinMetresStat = TEXT("gathers_at_aim_within_metres");

float UCataclysmSkillTemplate::GathersAtAimWithinCm() const
{
	// ASKED WITH THE SKILL'S TAGS, as `PullTowardAimCm` asks its stat, so a row scoped to The Gathering's tags reaches
	// that skill alone. NEVER BELOW NOUGHT.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(GathersAtAimWithinMetresStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Metres) * 100.0f;
}

const TCHAR* UCataclysmSkillTemplate::MeleeHitsPullToWithinMetresStat = TEXT("melee_hits_pull_to_within_metres");

float UCataclysmSkillTemplate::MeleePullToWithinCm() const
{
	// ASKED WITH THE SKILL'S TAGS, as `GathersAtAimWithinCm` asks its stat.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(MeleeHitsPullToWithinMetresStat), SkillTags, 0.0f) : 0.0f;
	if (Metres <= 0.0f || IsAMovementSkill())
	{
		return 0.0f;
	}

	// AND AN ATTACK THAT ALREADY MOVES WHAT IT STRIKES PULLS NOTHING: a knockback, a pull, a drag or a launch of its own,
	// with the player's rows in them (`ParamsNow`), as `ApplyForcedMovementTo` reads them.
	const FCataclysmSkillShapeParams Now = ParamsNow();
	const auto Names = [&Now](const TCHAR* Verb)
	{
		return UCataclysmShapeParamRows::ListHolds(Now.ForcedMovement, Verb);
	};
	const bool bMovesThemItself =
		Now.KnockbackCm > 0.0f || Names(TEXT("Pull")) || Names(TEXT("Drag")) || Names(TEXT("Launch"));
	return bMovesThemItself ? 0.0f : Metres * 100.0f;
}

FVector UCataclysmSkillTemplate::PullTowardAimPoint() const
{
	// THE CAST POINT, AND THE AIM WHERE THE SKILL STATES NO RANGE. Ruled 2026-12-05; the header says why.
	const float RangeCm = ScaledRangeCm();
	return RangeCm > 0.0f ? AimedPointWithin(RangeCm) : AimPoint();
}

float UCataclysmSkillTemplate::MeleeReachBonusCm() const
{
	if (Shape() != ECataclysmSkillShape::Strike)
	{
		return 0.0f;
	}

	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(
			GetAbilitySystemComponentFromActorInfo());
	if (!Mine)
	{
		return 0.0f;
	}

	// TWO STATS, ONE REACH: Overreach's metres times a hundred, plus the reach
	// enchantment's centimetres (issue #2883, D8). BELOW NOTHING WHEN A ROW
	// SHORTENS IT: "Your melee skills reach 50-100 centimetres less far" (D3-2,
	// the new-code drawbacks' slice 6, 2026-12-18) is the centimetres stat below
	// nothing. Its floor is applied to the whole reach, in
	// `WithMeleeReachBonusCm`, not here, because the floor is a share of the reach.
	// AND HEADLONG'S METRES ARE A ROW OF THE SAME STAT, scaled by what was moved on foot before THIS attack (2026-12-22).
	// SAID ONLY WHILE THE ATTACK RUNS: the figure stays on the skill after its use, and between two uses this is asked for
	// how near to a clicked enemy the character walks, which is the ordinary reach. Never for a Movement skill.
	const float MovedOnFoot = IsActive() && IsAMeleeAttackOnFoot() ? LastMetresMovedBeforeUse : -1.0f;
	const float Metres = Mine->StatForSkill(FName(MeleeReachMetresStat), SkillTags, 0.0f, /*SkillHealthCostPercent=*/-1.0f,
											FCataclysmBlowContext(), /*MetresMovedBeforeBlow=*/MovedOnFoot);
	const float Centimetres =
		Mine->StatForSkill(FName(MeleeReachCentimetresStat), SkillTags, 0.0f);
	const float FromTheStat = Metres * 100.0f + Centimetres;

	// AND WHAT A RUNNING SELF BUFF ADDS, BESIDE IT, TO A MELEE STRIKE. Issue #2885, the Death draft's N21, slice DS4: the
	// Spear's Grim Reach, "your attacks reach 3 meters farther", so the spear's swing reaches 6.3 m and Reaping Arc 10.
	// The stat's rows scope themselves to `Type.Melee`; a buff has no rows, so the same scope is asked here, of the
	// skill's own tags: a strike made with a melee weapon carries it (issue #944), the basic attack among them, and a
	// spell's strike does not. ASKED AFRESH RATHER THAN KEPT IN A STATIC, for the reason `CommitAndBegin` gives for its
	// own tags: a static filled before the tag table loaded would hold an invalid tag for the life of the process.
	const FGameplayTag MeleeTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
	const float FromABuff = MeleeTag.IsValid() && SkillTags.HasTag(MeleeTag) ? HeldMeleeReachCm(Avatar()) : 0.0f;
	return FromTheStat + FromABuff;
}

float UCataclysmSkillTemplate::WithMeleeReachBonusCm(float ReachBeforeBonusCm) const
{
	const float BonusCm = MeleeReachBonusCm();
	const float ReachCm = ReachBeforeBonusCm + BonusCm;
	if (BonusCm >= 0.0f)
	{
		return ReachCm;
	}

	// THE FLOOR, AND NEVER ABOVE THE REACH BEFORE THE ROW. The header says why.
	const float FloorCm = FMath::Min(ReachBeforeBonusCm, Params.RadiusCm * MeleeReachFloorShare);
	return FMath::Max(ReachCm, FloorCm);
}

float UCataclysmSkillTemplate::ScaledRadiusCm() const
{
	// ANYTHING CARRYING AN AREA TAG, which is the project owner's rule of
	// 2026-08-24. `Type.AOE` is the parent of PointBlank, Aura and Persistent,
	// and a tag query against a parent matches every child, so this one check
	// covers all three.
	//
	// NOT UCataclysmSkillEffects::IsAreaDamage, WHICH ANSWERS A DIFFERENT
	// QUESTION. That one names PointBlank and Aura as "the two tags that make a
	// skill's hit area damage", and it leaves Persistent out on purpose: a
	// charge that leaves a fire trail can itself be evaded, so its BLOW is not
	// area damage even though the trail is. Whether a blow can be evaded and
	// whether a skill's size follows the character's area of effect are not the
	// same question, and scoping this by the narrower one left 26 of the 63
	// skills carrying an area tag out.
	//
	// A RADIUS THAT IS NOT AN AREA AT ALL IS STILL LEFT ALONE. A plain Strike's
	// radius is how far it reaches and a plain Projectile's is how wide the bolt
	// is; neither is an area of effect, and growing them is not what the affix
	// says it does.
	//
	// AND AN AREA WITHOUT THE TAG IS TREATED AS ONE WITH IT: area of effect lengthens it and a range increase does not. One or
	// the other, never both (2026-12-23). See `RadiusIsAnAreaWithoutItsTag`.
	if (!SkillTags.HasTag(UCataclysmDamageCalculation::AreaDamageTag()) && !RadiusIsAnAreaWithoutItsTag())
	{
		// AND THAT REACH IS WHAT A RANGE INCREASE LENGTHENS. The Whip's Coil of
		// Embers: "your attack range is increased by 30%". The paragraph above
		// establishes that a radius which is not an area IS the reach of the
		// blow, so this is the one place in the function where the increase
		// belongs and the area branch below is the one place it does not.
		//
		// A SELF BUFF IS EXEMPT FROM ITS OWN INCREASE, and without this line Coil
		// of Embers would grow its own three metre coil to 3.9 while it ran. A
		// buff's radius that is no area (`RadiusIsAnAreaWithoutItsTag`) says how
		// close something has to come or whom the buff counts, which the row states
		// as a plain number and means as one.
		if (Shape() == ECataclysmSkillShape::SelfBuff)
		{
			return Params.RadiusCm;
		}

		// AND A MELEE STRIKE'S FLAT REACH LAST, after the range increase.
		// Issue #1515, Overreach.
		//
		// AND NEVER LESS THAN A TRAP'S TRIGGER RADIUS, for a strike cast from the trap (2026-12-23): see `LeastReachCm`.
		return FMath::Max(Params.LeastReachCm, WithMeleeReachBonusCm(Params.RadiusCm
			* (1.0f + HeldRangeIncreasePercent(Avatar()) / 100.0f)));
	}

	// AND AFTER AREA OF EFFECT TOO, for a melee strike that also carries an area
	// tag -- Backswing, Molten Cleave. Issue #1515, Overreach.
	//
	// AND HALF OF ALL THAT FOR A HOLDER OF BLACK STAR (the Singularity's tree, 2026-12-22), last, so that "half as wide" is half
	// of what the skill would have reached.
	return FMath::Max(Params.LeastReachCm, WithMeleeReachBonusCm(Params.RadiusCm * AreaOfEffectMultiplier())
		* (StrikesHalfAsWide() ? UCataclysmAreaStrikes::HalfWidth : 1.0f));
}

float UCataclysmSkillTemplate::SurelyReachesCm(const AActor* User, const FCataclysmWeaponSkill& Skill)
{
	const UAbilitySystemComponent* Source = UCataclysmTargeting::AbilitySystemOf(User);
	const UCataclysmAbilitySystemComponent* Theirs = Cast<const UCataclysmAbilitySystemComponent>(Source);
	const FGameplayTagContainer Tags = UCataclysmAbilitySystemComponent::EffectiveTagsFor(Skill.Tags, User);
	if (Skill.Shape == ECataclysmSkillShape::Projectile || Skill.Shape == ECataclysmSkillShape::Debuff)
	{
		const float Longer = Theirs ? Theirs->IncreasesForStat(FName(SkillRangeStat), Tags) : 0.0f;
		return Skill.Params.RangeCm * FMath::Clamp(1.0f + Longer, 0.0f, 1.0f);
	}
	if (Skill.Shape != ECataclysmSkillShape::Strike)
	{
		return 0.0f;
	}
	if (Skill.Params.StrikeLineCm > 0.0f)
	{
		return Skill.Params.StrikeLineCm;
	}

	// THE SAME STEPS AS `ScaledRadiusCm`, EACH TAKEN ONLY WHERE IT SHORTENS.
	const float StatedCm = Skill.Params.RadiusCm;
	float ReachCm = StatedCm;
	const bool bArea = Tags.HasTag(UCataclysmDamageCalculation::AreaDamageTag());
	// AND THE ONE A ROW MAKES A FULL CIRCLE (`UCataclysmStrikeSkill::RadiusIsAnAreaWithoutItsTag`).
	const bool bGrows = bArea || UCataclysmStrikeSkill::RowsMakeItAFullCircle(Theirs, Tags, Skill.Params.MaxTargets);
	if (bGrows && Source)
	{
		ReachCm *= FMath::Clamp(UCataclysmSkillEffects::AsMultiplierForSkill(
			Source, UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(),
			FName(UCataclysmItemModifiers::AreaOfEffectStat), Tags), 0.0f, 1.0f);
	}
	const float LessCm = Theirs
		? FMath::Min(0.0f, Theirs->StatForSkill(FName(MeleeReachMetresStat), Tags, 0.0f) * 100.0f
			+ Theirs->StatForSkill(FName(MeleeReachCentimetresStat), Tags, 0.0f))
		: 0.0f;
	if (LessCm < 0.0f)
	{
		ReachCm = FMath::Max(ReachCm + LessCm, FMath::Min(ReachCm, StatedCm * MeleeReachFloorShare));
	}
	if (bArea && UCataclysmAreaStrikes::StatOf(User, UCataclysmAreaStrikes::HalfAsWideStat, Tags) > 0.0f)
	{
		ReachCm *= UCataclysmAreaStrikes::HalfWidth;
	}
	return FMath::Max(ReachCm, Skill.Params.LeastReachCm);
}

bool UCataclysmSkillTemplate::StrikesAnArea() const
{
	static const FGameplayTag Aura =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Type.AOE.Aura")), /*ErrorIfNotFound=*/false);
	const ECataclysmSkillShape Mine = Shape();
	return Params.RadiusCm > 0.0f && Mine != ECataclysmSkillShape::Aura && Mine != ECataclysmSkillShape::SelfBuff
		&& SkillTags.HasTag(UCataclysmDamageCalculation::AreaDamageTag()) && !(Aura.IsValid() && SkillTags.HasTag(Aura))
		&& (GetDamagePercent() > 0.0f || Params.FinalHitPercent > 0.0f || Params.MaxDamagePercent > 0.0f);
}

bool UCataclysmSkillTemplate::StrikesHalfAsWide() const
{
	return StrikesAnArea()
		&& UCataclysmAreaStrikes::StatOf(Avatar(), UCataclysmAreaStrikes::HalfAsWideStat, SkillTags) > 0.0f;
}

FVector UCataclysmSkillTemplate::GatherBeforeTheStrike(const FCataclysmStrikeReach& Reach)
{
	if (!StrikesAnArea())
	{
		return Reach.Centre;
	}
	const bool bCollapses = bCollapseIsDue;
	bCollapseIsDue = false;
	return UCataclysmAreaStrikes::Gather(Avatar(), Reach, bCollapses, StrikesHalfAsWide(), TypeItsEffectsAreDrawnAs());
}

FVector UCataclysmSkillTemplate::GatherBeforeTheStrike(const FVector& Centre)
{
	FCataclysmStrikeReach Reach;
	Reach.Centre = Centre;
	Reach.ReachCm = ScaledRadiusCm();
	return GatherBeforeTheStrike(Reach);
}

bool UCataclysmSkillTemplate::WillCollapse() const
{
	// A FREE START THAT PAYS NOTHING SPENDS NOTHING, as for Requiem and Soul Fuel, and a later blow is no use of its own.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && (!bFreeRepeat || bFreeRepeatPaysCost) && !bLaterBlowOfAUse && StrikesAnArea()
		&& Mine->StatForSkill(FName(UCataclysmAreaStrikes::CollapseMorePerFervourStat), SkillTags, 0.0f) > 0.0f
		&& Mine->IsClassResourceFull();
}

void UCataclysmSkillTemplate::SpendTheFullBar()
{
	UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Mine)
	{
		return;
	}
	CollapseSpentThisUse = UCataclysmFervour::SpendAll(Mine);
	CollapseSpentForBerserking = CollapseSpentThisUse;
	bCollapseIsDue = true;

	// "1% MORE DAMAGE FOR EACH FERVOUR SPENT", the use's own cost among it ("An Ultimate's own cost is part of what is spent").
	const float PerFervour =
		UCataclysmAreaStrikes::StatOf(Avatar(), UCataclysmAreaStrikes::CollapseMorePerFervourStat, SkillTags);
	LastNextUseMoreMultiplier *= 1.0f + PerFervour * (FervourPaidThisCommit + CollapseSpentThisUse) / 100.0f;

	// AND IT IS A SPEND, recorded as Requiem's rest is (`UCataclysmStrikeSkill::ActivateAbility`).
	if (CollapseSpentThisUse > 0.0f)
	{
		Mine->NoteFervourSpent(CollapseSpentThisUse, &SkillTagsForStats());
		FCataclysmWarFervour::NoteFervourSpentOrDrained(Mine, CollapseSpentThisUse);
	}
}

void UCataclysmSkillTemplate::StrikeRoundAPoint(const FCataclysmStruckArea& Area, float DamagePercent, int32 MostEnemies,
												const TFunction<bool(AActor*)>& MayNotStrike)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || Area.Centres.IsEmpty())
	{
		return;
	}
	const FVector Centre = Area.Centres[0];
	const float Percent = DamagePercent >= 0.0f ? DamagePercent : PercentHitScaledGivesAnAlly(TArray<AActor*>());
	TArray<AActor*> Found = UCataclysmTargeting::FindEnemiesInSphere(World, Self, Centre, Area.RadiusCm);
	if (MayNotStrike)
	{
		Found.RemoveAll([&MayNotStrike](AActor* Each) { return MayNotStrike(Each); });
	}
	if (MostEnemies > 0 && Found.Num() > MostEnemies)
	{
		Found.SetNum(MostEnemies);
	}

	// ITS OWN AREA, and its own pull if the skill's sentence pulls to where it strikes. WHO EVADED THE STRIKE BEFORE THIS ONE IS
	// GIVEN BACK afterwards, for the caller, which lays that strike's effects next.
	const TArray<TWeakObjectPtr<const AActor>> EvadedBefore = EvadedLastBlow;
	TGuardValue<TOptional<FCataclysmStruckArea>> Here(StrikingArea, Area);
	TGuardValue<bool> NotPulledYet(bPulledFirst, false);
	TGuardValue<TOptional<FVector>> Toward(PullsThisUseToward,
										   PullsBeforeItStrikes() ? TOptional<FVector>(Centre) : PullsThisUseToward);
	// AND A BURST THAT PULLS TO ITS OWN CENTRE PULLS TO THIS ONE'S (Dark Star's enchantment, 2026-12-23).
	TGuardValue<TOptional<FVector>> Bursting(
		ItsShotBurstsAt, FromWornRows(PullsToWhereItBurstsStat) > 0.0f ? TOptional<FVector>(Centre) : ItsShotBurstsAt);

	// AN ATTACK OF ITS OWN, which counts whom it strikes together, AT NO LESS THAN THE FIRST BOUGHT: Berserking emptied the bar
	// on that one, and both are the same use.
	const bool bBegan = BeginAttackOn(Found);
	AttackIncreasedDamageBoughtPercent = FMath::Max(AttackIncreasedDamageBoughtPercent, BoughtByTheLastStrike);
	HitTargets(Found, Percent);
	if (bBegan)
	{
		EndAttack();
	}
	TArray<AActor*> Landed;
	for (AActor* Each : Found)
	{
		if (IsValid(Each) && BlowLandedOn(Each))
		{
			Landed.Add(Each);
		}
	}
	for (AActor* Each : Landed)
	{
		ApplyNamedEffectsTo(Each);
	}
	if (DrawTheStrikeAt(Centre, Area.RadiusCm))
	{
		DrawOnTheStruck(Landed, Centre);
	}
	else
	{
		UCataclysmStrikeEffect::PlayAt(Self, Centre, FVector::ForwardVector,
									   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), Area.RadiusCm);
	}
	EvadedLastBlow = EvadedBefore;
}

void UCataclysmSkillTemplate::BeginToCircle(const FCataclysmStruckArea& Struck, float DamagePercent, int32 MostEnemies)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float Share = UCataclysmAreaStrikes::StatOf(Self, UCataclysmAreaStrikes::CirclesYouPercentStat, SkillTags);
	UAbilitySystemComponent* const System = GetAbilitySystemComponentFromActorInfo();
	if (Share <= 0.0f || !World || !System || bCirclesYou || !AimsItsArea() || UsesThatCircle.Contains(UseNumber))
	{
		return;
	}
	// ONCE FOR A USE, however many times the use itself strikes: "strikes where you aimed it, then circles you".
	UsesThatCircle.Add(UseNumber);
	if (UsesThatCircle.Num() > 16)
	{
		UsesThatCircle.RemoveAt(0);
	}

	// ONCE ROUND IN ITS FOUR SECONDS, a judgement: the page states the distance and the four strikes and not where they fall.
	// FROM THE SIDE IT STRUCK FIRST.
	FVector Way = Struck.Centres[0] - Self->GetActorLocation();
	Way.Z = 0.0f;
	Way = Way.GetSafeNormal(UE_SMALL_NUMBER, Self->GetActorForwardVector().GetSafeNormal2D());
	const float Percent = (DamagePercent >= 0.0f ? DamagePercent : PercentHitScaledGivesAnAlly(TArray<AActor*>())) * Share / 100.0f;
	// HELD BY THE ABILITY SYSTEM AND NOT BY THIS SKILL: the engine clears every timer bound to an ability as the ability ends,
	// and a use that strikes once ends with that strike. Bound to the skill, no later strike ever came (2026-12-22).
	const TWeakObjectPtr<UCataclysmSkillTemplate> Mine(this);
	const FCataclysmUseFigures Figures = FiguresOfThisUse();
	const float RadiusCm = Struck.RadiusCm;
	for (int32 Which = 1; Which <= UCataclysmAreaStrikes::CircleStrikes; ++Which)
	{
		FTimerHandle Unused;
		World->GetTimerManager().SetTimer(
			Unused,
			FTimerDelegate::CreateWeakLambda(System, [Mine, Figures, Way, RadiusCm, Percent, MostEnemies, Which]()
			{
				if (UCataclysmSkillTemplate* const Skill = Mine.Get())
				{
					Skill->CircleOnce(Figures, Way, RadiusCm, Percent, MostEnemies, Which);
				}
			}),
			UCataclysmAreaStrikes::CircleEverySeconds * Which, /*bLoop=*/false);
	}
}

void UCataclysmSkillTemplate::CircleOnce(FCataclysmUseFigures Figures, FVector FirstWay, float RadiusCm, float DamagePercent,
										 int32 MostEnemies, int32 Which)
{
	AActor* Self = Avatar();
	if (!IsValid(Self) || UCataclysmSkillEffects::IsDead(Self))
	{
		return;
	}
	const FVector Way =
		FirstWay.RotateAngleAxis(360.0f * (Which - 1) / UCataclysmAreaStrikes::CircleStrikes, FVector::UpVector);
	const FCataclysmStruckArea Area(Self->GetActorLocation() + Way * UCataclysmAreaStrikes::CircleMetres * 100.0f, RadiusCm);

	// AT THE FIGURES OF THE USE IT BELONGS TO, whatever the skill has done since. AN AREA STRIKE LIKE ANY OTHER, so Binary and
	// Lasting Pull act on it, and it begins no circle of its own.
	const FCataclysmUseFigures Since = FiguresOfThisUse();
	TakeTheFiguresOf(Figures);
	{
		TGuardValue<bool> Circling(bCirclesYou, true);
		FCataclysmAreaStrike Strike(*this, TOptional<FCataclysmStruckArea>(Area), DamagePercent, MostEnemies);
		StrikeRoundAPoint(Area, DamagePercent, MostEnemies, nullptr);
	}
	TakeTheFiguresOf(Since);
}

float UCataclysmSkillTemplate::ScaledGroundRadiusCm() const
{
	return Params.GroundRadiusCm * AreaOfEffectMultiplier();
}

ACataclysmGroundZone* UCataclysmSkillTemplate::LeaveGroundAt(const FVector& Location)
{
	// A patch is a path whose two ends are the same point.
	return LeaveGroundAlong(Location, Location);
}

namespace
{
	/**
	 * What share of its stated time a persistent area this skill leaves lasts, as a multiplier: 1 with no row.
	 * Ruled 2026-10-06, for "Persistent AOE effects expire 40%-60% faster".
	 */
	float PersistentAreaDurationMultiplier(const UAbilitySystemComponent* AbilitySystem,
										   const FGameplayTagContainer& SkillTags)
	{
		const UCataclysmAbilitySystemComponent* Asking = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
		const float Share = Asking
			? Asking->StatForSkill(FName(UCataclysmDamageCalculation::PersistentAreaDurationStat), SkillTags, UCataclysmDamageCalculation::NormalPersistentAreaDuration)
			: UCataclysmDamageCalculation::NormalPersistentAreaDuration;
		return FMath::Max(0.0f, Share) / 100.0f;
	}

	/**
	 * Ends every ground zone and terrain this character's skills left, when the character may hold only one. Called
	 * just before a new one is made. Ruled 2026-10-06, for "You can only have 1 persistent AOE effect active at a
	 * time". A floor rule's zone has another owner and is not touched.
	 */
	void EndEarlierPersistentAreasIfOnlyOne(AActor* Self, const UAbilitySystemComponent* AbilitySystem,
											const FGameplayTagContainer& SkillTags,
											const FCataclysmOneCastsSweeps* SparesCast = nullptr,
											const TArray<TWeakObjectPtr<AActor>>* SparesTerrain = nullptr)
	{
		const UCataclysmAbilitySystemComponent* Asking = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
		if (!Self || !Asking
			|| Asking->StatForSkill(FName(UCataclysmDamageCalculation::OnlyOnePersistentAreaStat), SkillTags, 0.0f) <= 0.0f)
		{
			return;
		}
		for (TActorIterator<ACataclysmGroundZone> Zone(Self->GetWorld()); Zone; ++Zone)
		{
			// NOR A ZONE THAT IS NONE OF ITS OWNER'S PERSISTENT AREAS: the temporal rift, 2026-10-19.
			// NOR A PATCH OF THE CAST BEING LAID: Earthquake's star (WAR-HAM-H-1), K4, accepted 2026-12-10. The centre
			// and every fissure of the newest cast count as one persistent area together, so the row leaves a star.
			if (Zone->GetOwner() == Self && !Zone->bLastsTheFloor && !Zone->bIsNotAPersistentArea
				&& !(SparesCast && Zone->OneCastsSweeps.Get() == SparesCast))
			{
				// IT ENDS, SO IT CLOSES, for ground a row gives an end of its own (Gravity Well, 2026-12-23).
				Zone->ClosesNow();
				Zone->Destroy();
			}
		}
		for (TActorIterator<ACataclysmTerrain> Terrain(Self->GetWorld()); Terrain; ++Terrain)
		{
			// NOR TERRAIN THE SAME USE LEFT AND KEEPS: Break the World's bowls are one area (DEM-HAM-U-4, ruled 2026-12-19).
			if (Terrain->GetOwner() == Self
				&& !(SparesTerrain && SparesTerrain->Contains(TWeakObjectPtr<AActor>(*Terrain))))
			{
				Terrain->Destroy();
			}
		}
	}
}

ACataclysmTerrain* UCataclysmSkillTemplate::LeaveTerrainAlong(
	const FVector& Start, const FVector& End, float SizeFraction)
{
	const ECataclysmTerrainKind Kind =
		ACataclysmTerrain::KindFromCell(Params.Terrain);
	if (Kind == ECataclysmTerrainKind::None)
	{
		// The ordinary case: 398 of the 403 rows in the sheet leave no terrain.
		return nullptr;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}

	if (Params.TerrainSizeCm <= 0.0f || Params.TerrainDuration <= 0.0f)
	{
		// A kind with no size or no duration would be terrain occupying nothing
		// or vanishing at once, which reads as working and is not. All five rows
		// state both, so reaching here means the imported table is older than the
		// sheet.
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' states Terrain='%s' and no size or no duration, so none "
				 "was left. Run tools/generate_datatable_assets.py."),
			*SkillName, *Params.Terrain);
		return nullptr;
	}

	// WIDENED BY THE CHARACTER'S AREA OF EFFECT, the same as the burning ground
	// and the strike itself. Terrain is an area the skill covers, and a passive
	// node saying "+15% area of effect" has no reason to widen a patch of fire
	// and leave a thicket of spears the size the sheet wrote.
	//
	// A WALL IS NOT WIDENED BY IT HERE, because its size is a length rather than a
	// radius and its two ends are handed in already: Upthrust's caller has lengthened
	// its ridge by it, and Shield Wall, which carries no area tag, has not. `ACataclysmTerrain::Spawn`
	// reads the length off those ends and ignores the size for a wall.
	//
	// AND NARROWED FOR A CRACK by the share its caller passes (DEM-HAM-P-3, 2026-12-12); 1 for every other caller.
	const float SizeCm = Params.TerrainSizeCm * AreaOfEffectMultiplier() * SizeFraction;

	// THE HOLD COMES FROM `ForcedMovementDuration`, WHICH IS WHY THICKET PINS FOR
	// THE SAME SIX SECONDS EITHER WAY. Its row states "pinning everything caught
	// for 6 seconds" and "anything that walks into them is pinned as well", and
	// reading one number for both is what stops those two drifting apart.
	//
	// THE TERRAIN'S OWN LIFETIME IS LENGTHENED BY `skill_duration`, issue #1833:
	// "Your support ability duration is increased" reaches Groundbreaker's
	// terrain, ruled 2026-09-30. Only this skill's own stat: a buff or debuff
	// duration row does not reach terrain time.
	// AND FOR THE SHARE OF THAT TIME A ROW LEAVES IT, and with every earlier area ended first when the character may
	// hold only one. Ruled 2026-10-06.
	const UAbilitySystemComponent* TerrainOwnerSystem = UCataclysmTargeting::AbilitySystemOf(Self);
	const float Lasts = Params.TerrainDuration * OwnDurationMultiplier(/*bIsBuff=*/false)
		* PersistentAreaDurationMultiplier(TerrainOwnerSystem, SkillTags);
	EndEarlierPersistentAreasIfOnlyOne(Self, TerrainOwnerSystem, SkillTags, /*SparesCast=*/nullptr, &TerrainKeptByThisUse);
	// A RING OF WALL ROUND THE NEAR END INSTEAD, when a row says so (DEM-HAM-S-2, 2026-12-13). See `WallRingCm`.
	const float RingCm = WallRingCm();
	// OR HALF A RING ROUND THE NEAR END, ITS MIDDLE TOWARD THE FAR END, its bend as long as the row's metres (Shield
	// Wall's skill enchantment, WAR-SHD-S-3, 2026-12-19). See `WallHalfRingLengthCm`.
	const float BentCm = RingCm > 0.0f ? 0.0f : WallHalfRingLengthCm();
	ACataclysmTerrain* Terrain = RingCm > 0.0f
		? ACataclysmTerrain::SpawnWallRing(Self, Start, RingCm, Lasts, Params.ForcedMovementDuration)
		: BentCm > 0.0f
		? ACataclysmTerrain::SpawnWallRing(Self, Start, BentCm / UE_PI, Lasts, Params.ForcedMovementDuration,
											 HalfRingDegrees, End - Start)
		: ACataclysmTerrain::Spawn(
			Self, Kind, Start, End, SizeCm, Lasts,
			Params.ForcedMovementDuration);

	if (Terrain)
	{
		// WHOM THE BLOW THREW UP COMES DOWN BESIDE THE WALL, never on it (ruled 2026-12-23).
		Terrain->SetBesideTheWall(ThrownByThisBlow);
		// THE DUST RUNS AS FAR AS THE BLOW STRIKES, further than the ground breaks for a longer melee reach (the coordinating
		// session's ruling of 2026-12-23). NOT FOR A SHARE OF THE TERRAIN: each of three bowls is struck as wide as it is.
		const bool bUnderTheWholeBlow = SizeFraction == 1.0f
			&& (Kind == ECataclysmTerrainKind::Pit || Kind == ECataclysmTerrainKind::Wall);
		Terrain->WearTheLookOf(LooksAs(), TypeItsEffectsAreDrawnAs(), bUnderTheWholeBlow ? ScaledRadiusCm() : 0.0f, StrikesHalfAsWide());
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' left %s terrain for %.1fs."),
			*SkillName, *Params.Terrain, Lasts);
	}
	ThrownByThisBlow.Reset();

	return Terrain;
}

ACataclysmGroundZone* UCataclysmSkillTemplate::LeaveGroundAlong(
	const FVector& Start, const FVector& End)
{
	if (!Params.LeavesGround())
	{
		return nullptr;
	}

	// THE GROUND STATES WHAT IT DEALS AND THIS READS IT. Every skill that leaves
	// ground carries a GroundPercent, added on issue #361: the percent of the
	// skill's own damage that patch deals per second, set so that standing in it
	// for its whole GroundDuration costs exactly one hit of the skill.
	//
	// IT USED TO BE DERIVED FROM THE BURN EFFECT INSTEAD, and that was wrong in a
	// way nothing reported. Burn is 20% of a hit over 4 seconds, so every patch
	// dealt 5% of the skill's damage per second whatever its own duration was --
	// which made a three second patch worth 15% of a hit and a ten second one
	// worth 50%. A longer patch was automatically a bigger one, which is the
	// exact property issue #361's rule was chosen to remove. Issue #590.
	if (Params.GroundPercent <= 0.0f)
	{
		// A patch with a radius and a duration and no stated damage would burn
		// visibly and hurt nobody, which reads as working. The generator writes
		// GroundPercent on every row that leaves ground (20 rows of
		// WeaponSkills.csv on 2026-12-06), so reaching here means the imported
		// table is older than the sheet.
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' leaves ground and states no GroundPercent, so that ground "
				 "would deal nothing. None was left. Run "
				 "tools/generate_datatable_assets.py."),
			*SkillName);
		return nullptr;
	}

	ACataclysmGroundZone* const Zone = LeaveZoneAlong(Start, End, ScaledGroundRadiusCm(), Params.GroundDuration, Params.GroundPercent,
													  /*bTheSkillsOwnGround=*/true, OwnGroundSource);
	// AND WHAT THE BLOW DID TO THE FLOOR UNDER IT: slag or a pool of lava, for a skill that has a look for it.
	if (Zone && Avatar())
	{
		ACataclysmGroundLook::OpenUnder(*Avatar(), LooksAs(), *Zone, CastOrigin(), TypeItsEffectsAreDrawnAs());
	}
	return Zone;
}

void UCataclysmSkillTemplate::LeaveGroundAlongPath(const TArray<FVector>& Path)
{
	if (Path.Num() == 2)
	{
		LeaveGroundAlong(Path[0], Path[1]);
		return;
	}
	TGuardValue<TSharedPtr<FCataclysmOneCastsSweeps>> Laying(LayingForOneCast, MakeShared<FCataclysmOneCastsSweeps>());
	for (int32 Index = 1; Index < Path.Num(); ++Index)
	{
		LeaveGroundAlong(Path[Index - 1], Path[Index]);
	}
}

TArray<ACataclysmGroundZone*> UCataclysmSkillTemplate::LeaveGroundStarAt(
	const FVector& Centre, const FVector& Ahead, ACataclysmGroundZone* CentreZone)
{
	TArray<ACataclysmGroundZone*> Fissures;
	if (!Params.LeavesGround())
	{
		return Fissures;
	}
	const AActor* Self = Avatar();
	const UCataclysmAbilitySystemComponent* Asking =
		Self ? Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)) : nullptr;
	if (!Asking)
	{
		return Fissures;
	}

	// HOW MANY, AND HOW FAR, asked with the skill's own tags. A WHOLE NUMBER OF FISSURES: the generator refuses a row
	// stating a fraction of one, and this rounds whatever several rows add up to.
	const int32 Count = FMath::RoundToInt(
		Asking->StatForSkill(FName(UCataclysmDamageCalculation::GroundStarFissuresStat), SkillTags, 0.0f));
	// THE LENGTH AS WRITTEN: area of effect makes the ground wider and never longer. Ruled 2026-12-23, in place of K5, which
	// lengthened it too: at 200% more area a fissure was 24 metres long, longer than the screen shows. A FREE START'S RADIUS
	// SHARE STILL SHORTENS IT, K6: Colossus's own Earthquake is that much smaller in every direction.
	const float LengthCm =
		Asking->StatForSkill(FName(UCataclysmDamageCalculation::GroundStarLengthMetresStat), SkillTags, 0.0f) * 100.0f
		* (bFreeRepeat ? FMath::Max(0.0f, FreeRepeatRadiusShare) : 1.0f);
	if (Count < 1 || LengthCm <= 0.0f)
	{
		return Fissures;
	}

	// ALONG THE GROUND, the first along the facing the Strike already uses, and the caster's facing where that is flat
	// nought, as `AimDirection` falls back.
	FVector First(Ahead.X, Ahead.Y, 0.0f);
	if (!First.Normalize())
	{
		const FVector Facing = Self->GetActorForwardVector();
		First = FVector(Facing.X, Facing.Y, 0.0f);
		if (!First.Normalize())
		{
			First = FVector::ForwardVector;
		}
	}

	// ONE RECORD FOR THE WHOLE CAST: the centre circle and every fissure. K2, K3 and K4.
	const TSharedPtr<FCataclysmOneCastsSweeps> OneCast = MakeShared<FCataclysmOneCastsSweeps>();
	if (IsValid(CentreZone))
	{
		CentreZone->OneCastsSweeps = OneCast;
	}
	TGuardValue<TSharedPtr<FCataclysmOneCastsSweeps>> Laying(LayingForOneCast, OneCast);
	for (int32 Each = 0; Each < Count; ++Each)
	{
		const FVector Direction = First.RotateAngleAxis(360.0f * Each / Count, FVector::UpVector);
		if (ACataclysmGroundZone* Fissure = LeaveGroundAlong(Centre, Centre + Direction * LengthCm))
		{
			Fissures.Add(Fissure);
		}
	}
	return Fissures;
}

const FName UCataclysmSkillTemplate::OwnGroundSource(TEXT("OwnGround"));
const FName UCataclysmSkillTemplate::LingeringRotMergeKey(TEXT("LingeringRot"));
const FName UCataclysmSkillTemplate::ChaosPoolMergeKey(TEXT("ChaosPool"));

FName UCataclysmSkillTemplate::MergeKeyFor(FName Source) const
{
	// THE ROW, WHICH NAMES THE SKILL IN THE DATA, or the skill's name where it was made with none, as a test's skill
	// is. Two uses of one skill share it whichever slot or instance cast them.
	const FString Skill = SkillRow.IsNone() ? SkillName : SkillRow.ToString();
	return FName(*FString::Printf(TEXT("%s|%s"), *Skill, *Source.ToString()));
}

ACataclysmGroundZone* UCataclysmSkillTemplate::LeaveRowZoneAt(const TCHAR* SecondsStat, const FVector& Location,
															  float AtLeastCm, const FVector& CameAlong)
{
	// A SKILL THAT STATES GROUND KEEPS ITS OWN AND GETS NONE FROM A ROW. Ruled 2026-10-06.
	if (Params.LeavesGround())
	{
		return nullptr;
	}

	const AActor* Self = Avatar();
	const UCataclysmAbilitySystemComponent* Asking =
		Self ? Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)) : nullptr;
	// ASKED WITH THE SKILL'S TAGS, so a row restricted to charge skills or to spells reaches only those.
	const float Seconds = Asking ? Asking->StatForSkill(FName(SecondsStat), SkillTags, 0.0f) : 0.0f;
	if (Seconds <= 0.0f)
	{
		return nullptr;
	}

	// THE ROW'S ZONE STAT IS ITS SOURCE in the merge key, so a skill under both zone rows keeps two kinds of zone
	// that never merge into each other. Ruled 2026-12-06.
	ACataclysmGroundZone* const Zone =
		LeaveZoneAlong(Location, Location, FMath::Max(AtLeastCm, RowZoneRadiusCm * AreaOfEffectMultiplier()), Seconds,
					   RowZonePercentPerSweep, /*bTheSkillsOwnGround=*/false, FName(SecondsStat));
	// SHOWN AS THE SKILL'S OWN LOOK FOR IT, AS WIDE AS IT IS: one merged into an earlier patch has grown by now.
	if (Zone && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::LeftBehind))
	{
		ShowTheZoneAsItsOwn(*Zone, CameAlong);
	}
	return Zone;
}

void UCataclysmSkillTemplate::ShowTheZoneAsItsOwn(ACataclysmGroundZone& Zone, const FVector& CameAlong) const
{
	const AActor* const Self = Avatar();
	if (!Self)
	{
		return;
	}
	FCataclysmVisualPlace Place;
	Place.At = Zone.GetActorLocation();
	// THE WAY IT CAME, for a weapon that stands in it.
	Place.Toward = Place.At + CameAlong.GetSafeNormal2D() * 100.0;
	Place.RadiusCm = Zone.RadiusCm;
	Place.bFromADevice = CastingDevice() != nullptr;
	Zone.ShowAs(FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::LeftBehind, Place));
}

const TCHAR* UCataclysmSkillTemplate::TrapBurningPatchSecondsStat = TEXT("trap_burning_patch_seconds");

void UCataclysmSkillTemplate::LeaveTheTrapsBurningPatch()
{
	if (!ACataclysmMinion::SkillTrapCasting(this))
	{
		return;
	}
	const bool bStrikes = Shape() == ECataclysmSkillShape::Strike;
	LeaveRowZoneAt(TrapBurningPatchSecondsStat, bStrikes ? CastOrigin() : FreeRepeatAim, bStrikes ? ScaledRadiusCm() : 0.0f);
}

FGameplayTagContainer UCataclysmSkillTemplate::WithoutDeliveryTags(const FGameplayTagContainer& Tags)
{
	FGameplayTagContainer Without = Tags;
	for (const TCHAR* Delivery : {TEXT("Type.Melee"), TEXT("Type.Ranged"), TEXT("Type.Projectile"), TEXT("Type.Spell"),
								  TEXT("Type.Strike")})
	{
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(Delivery), /*ErrorIfNotFound=*/false);
		if (Tag.IsValid())
		{
			Without.RemoveTag(Tag);
		}
	}
	return Without;
}

ACataclysmGroundZone* UCataclysmSkillTemplate::LeaveZoneAlong(
	const FVector& Start, const FVector& End, float RadiusCm, float Seconds, float PercentPerSweep,
	bool bTheSkillsOwnGround, FName Source)
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}

	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Self);

	// AND A SKILL TRAP'S GROUND IS PRICED AS THE TRAP'S, WHEN IT IS LAID. Ruled 2026-10-21 by the coordinating session
	// (Z1 (a)): "A trap's zone is priced as the trap's when it is laid (the Type.Trap minion_damage increases and more),
	// and its sweeps raise no deployable_hit". The trap standing (a Strike's ground, laid in the cast) or already used up
	// (a shot's ground, laid where it ends, after the trap is gone), found as `UCataclysmSkillEffects::ApplyHit` finds
	// it. Its increases join the bucket the caster's own are in, as they join a blow's, and its "more" multiplies the
	// whole; the zone's target is not known, so none is given. Nothing for every other use.
	//
	// WORKED OUT BEFORE THE TICK SINCE #2234 (ruling 7, 2026-10-24): the trap's increases go into the tick's one
	// bracket below, beside the line's own and the spent charge's, as `ApplyHit` adds `TrapIncreases` beside `Bought`.
	// `TrapsPartOfTheTick` is left holding the trap's "more" alone.
	UCataclysmAbilitySystemComponent* const LaysForATrap =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
	UCataclysmAbilitySystemComponent::FSpentSkillTrap SpentTrap;
	float TrapIncreases = 0.0f;
	float TrapsPartOfTheTick = 1.0f;
	const ACataclysmMinion* const LayingTrap = ACataclysmMinion::SkillTrapCasting(this);
	if (LaysForATrap && !ACataclysmMinion::SkillGadgetCasting(this)
		&& (LayingTrap || LaysForATrap->SpentSkillTrapNamed(FreeRepeatCastBy, SpentTrap)))
	{
		// AND WHAT THE TRAP ITSELF CARRIES SINCE 2026-12-21, as its blows do: Reinforced Housing's "Each earlier trigger gives
		// it 20% more damage" and Overwhelming Presence's "the new trap deals 50% more damage". Until then a kept trap's
		// ground was priced as its first trigger's.
		float TrapMore = 1.0f;
		LaysForATrap->TrapDamageNamingTrap(
			SkillTags, /*Target=*/nullptr, TrapIncreases, TrapMore,
			LayingTrap ? TWeakObjectPtr<const AActor>(LayingTrap) : TWeakObjectPtr<const AActor>(FreeRepeatCastBy),
			LayingTrap ? LayingTrap->SkillTrapTriggersMade : SpentTrap.Triggering,
			LayingTrap ? LayingTrap->MadeRoomMorePercent : SpentTrap.MadeRoomMorePercent);
		TrapsPartOfTheTick = TrapMore;

		// AND IT LASTS AS MUCH LONGER AS THE ROWS THAT NAME TRAPS SAY: "Damage over time from your traps lasts 50% longer"
		// (Death Ground at 6 points, the Saboteur tree edit, 2026-12-21), and ground is damage over time since 2026-12-09.
		// ONLY THOSE ROWS, so what the same rows give without the trap's tag is taken off: every other increase of how long
		// damage over time lasts reaches no ground, a trap's or any other, as before. A judgement.
		const FName DotDuration(TEXT("dot_duration"));
		FGameplayTagContainer NotATraps = SkillTags;
		NotATraps.RemoveTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false));
		Seconds *= 1.0f + LaysForATrap->IncreasesForStat(DotDuration, SkillTags)
			- LaysForATrap->IncreasesForStat(DotDuration, NotATraps);
	}

	// PRICED WITH THE CASTER'S MODIFIERS APPLIED, and priced once, when the
	// ground is created. A patch outlives the skill that left it and can outlive
	// the buff that was up at the time, so the alternative -- reading the
	// caster's modifiers on every tick -- would make a buff that has expired
	// keep paying, or stop paying part way through a patch the player already
	// earned. The design says the ground burns for a duration, not that it
	// tracks the caster.
	//
	// AND A SKILL GADGET'S GROUND IS PRICED AS THE GADGET'S BLOW IS, FOR ITS AGE AND STILLNESS ONLY. Ruled 2026-10-16,
	// skill gadgets stack 2 (P2): while `PerTick` is worked out the caster's conditions read the gadget's age and
	// stillness, and the scope ends before the zone is laid, so the zone's own rows are judged on the caster. No flat
	// row and no `deployable_hit`: a tick is not a hit. Nothing for every other use: the gadget is null.
	//
	// AND, SINCE #2234, FROM THE CASTER'S WHOLE ATTACK DAMAGE LINE AND NOT THE ATTRIBUTE. The option the owner chose on
	// 2026-10-23: "A ground patch and a reflected self-hit read the full attack-damage line. Conditions about you are
	// judged when the patch is laid or the blow copied; conditions about the enemy struck do not apply to a patch."
	// So the caster's conditioned, scaled and skill-type rows are judged now, with the skill's tags (rulings 1 to 3),
	// and no row about an enemy reaches it: there is no target and no blow (ruling 5). Inside the gadget's scope, so a
	// gadget's ground takes "Gadgets deal ..." and the gadget-age rows, judged on the gadget (ruling 6). NOT THE FLAT
	// SHARE OF MAXIMUM HEALTH a gadget's blow takes: that row says "per hit", and a tick is not a hit. THE SPENT CHARGE
	// AND THE TRAP'S INCREASES JOIN THE LINE'S IN ONE BRACKET (ruling 7), so they add to it rather than multiply it; the
	// effectiveness spent and the trap's "more" multiply the whole. For a caster with no line this is the figure it was,
	// except a patch carrying both a spent charge and a trap's increases, whose two now add instead of multiplying.
	//
	// GROUND IS DAMAGE OVER TIME, SINCE 2026-12-09, AND THIS REPLACES PART OF THE RULING ABOVE. The owner: "burning
	// ground would be dot", then "All ground", then "keep buffs raising ground damage too. If it's something you can
	// apply/inflict/etc then increasing your damage should also increase the damage of that thing". So the tick is asked
	// with `GroundTags`: the skill's tags WITHOUT ITS DELIVERY TAGS (`WithoutDeliveryTags`) and WITH `Keyword.DoT`.
	// - A row scoped to melee, ranged, projectile or spell no longer reaches ground, and a spell's spell damage is no
	//   longer added to it (until then #2498 added it).
	// - Every other attack damage row still does -- unscoped, slot-scoped and element-scoped -- as does a buff.
	// - `dot_damage` now does: its increases join the one bracket, and its "more" multiplies the whole.
	// The expression is `UCataclysmSkillEffects::DamageOverTimeWithNoTarget` since 2026-12-21, shared with Wade In.
	// The rest of the 2026-10-23 ruling stands: conditions about you are judged when the patch is laid, none about the
	// enemy struck, and the spent charge and the trap's increases stay in the bracket.
	const FGameplayTagContainer GroundTags = [this]()
	{
		FGameplayTagContainer Tags = WithoutDeliveryTags(SkillTags);
		const FGameplayTag OverTime = UCataclysmDamageCalculation::DamageOverTimeTag();
		if (OverTime.IsValid())
		{
			Tags.AddTag(OverTime);
		}
		return Tags;
	}();
	UCataclysmAbilitySystemComponent::FPricingASkillGadgetsBlow PricedForTheGadget(
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)),
		ACataclysmMinion::SkillGadgetCasting(this));
	// AND WITHERED TOUCH ON THE CASTER, ruled 2026-10-26 (#2541): the curse cuts a figure priced through the player's
	// own damage pricing, and a patch is priced so, here and once. A "less" on the whole tick, as `ApplyHit` takes it
	// off the whole blow. NOT FOR A USE A MINION CAST IN THE CASTER'S NAME, a skill gadget's, a skill trap's or a
	// gadget's copy: each names the minion in `FreeRepeatCastBy`, as `ApplyHit` leaves out a blow naming one in
	// `NamedCastBy` and `ApplyDamageOverTime` an effect whose skill names one. A minion's own pool is laid in its own
	// name, and the curse is on the player, not on the minion.
	const float KeptUnderTheCurse =
		FreeRepeatCastBy.IsExplicitlyNull() ? UCataclysmSkillEffects::KeptUnderWitheredTouch(Self) : 1.0f;
	const float PerTick = UCataclysmSkillEffects::DamageOverTimeWithNoTarget(
							AbilitySystem, GroundTags, GetDamagePercent(),
							/*ExtraIncreases=*/FMath::Max(0.0f, LastNextUseIncreasePercent) / 100.0f + TrapIncreases)
						* PercentPerSweep / 100.0f
						// AND ANY EFFECTIVENESS SPENT, a "more" on the whole figure. Issue #1833.
						* FMath::Max(0.0f, LastNextUseMoreMultiplier)
						* KeptUnderTheCurse;
	PricedForTheGadget.End();

	// AND HOW WIDE IT BECOMES WHERE A ROW WIDENS THE PATCH IT MERGES INTO (Dent, 2026-12-23), asked while that patch stands.
	const float WidensToCm = bTheSkillsOwnGround ? OwnGroundWidensToCm(Start, End, RadiusCm) : 0.0f;

	ACataclysmGroundZone* Zone = LeaveAZoneFor(
		Self, Start, End, RadiusCm, Seconds, PerTick * TrapsPartOfTheTick, SkillTags,
		// A ROW'S ZONE IS HANDED THE SKILL'S DAMAGE TYPE BY NAME. Ruled 2026-10-06. A skill's own ground is
		// left without one, as it was before this, and deals its owner's.
		/*HandedDamageType=*/bTheSkillsOwnGround ? FName() : DamageTypeName(),
		/*AilmentOfType=*/DamageTypeName(),
		// AND THIS SKILL, SO EVERY SWEEP NAMES IT. Issue #1585, ruled 2026-11-01: a kill by the zone is this skill's.
		/*LeftBy=*/this,
		// AND THE SKILL'S OWN GROUND IS DRAWN IN THE SKILL'S TYPE, AND ONLY DRAWN. Issue #818, ruled by the
		// coordinating session 2026-11-02: only ground a player's skill leaves changes colour. The owner first, then
		// the skill, so a creature casting a player's skill still has its ground drawn in its own type. The damage
		// type above stays unset for this ground: only an enemy's damage is typed (ruled 2026-08-12). A row's zone
		// is drawn in the type it is handed above, as before, and is given nothing here.
		/*DrawnAsType=*/bTheSkillsOwnGround ? UCataclysmGroundEffect::DamageTypeFor(Self, ElementTag()) : FName(),
		// AND IT MERGES INTO A LIVE PATCH OF THIS SKILL AND SOURCE THAT HOLDS ITS CENTRE. Ruled 2026-12-06.
		// BUT NEVER A GADGET'S AURA, which is laid again and again round one gadget: merging would widen it each time, and
		// would make the auras of two gadgets one (2026-12-23).
		/*MergesAs=*/Params.bOnlyItsGround ? FName() : MergeKeyFor(Source),
		// AND THE CAST IT IS ONE PATCH OF, while `LeaveGroundStarAt` lays a star. None otherwise. 2026-12-10.
		/*OneCast=*/LayingForOneCast);

	// AND THE RECORD THE PATCHES OF ALL THE CASTS OF ITS VOLLEY SHARE, WHEN A GADGET'S VOLLEY CAST THIS USE (2026-12-21): an
	// enemy standing in several is damaged once a second between them. BESIDE THE CAST'S OWN RECORD, not in its place, so
	// patches of two casts still merge as any two casts' do, and the patches of one star still do not.
	if (const UCataclysmAbilitySystemComponent* const Laying =
			Zone ? Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()) : nullptr)
	{
		if (const FCataclysmCastOfAVolley* const Which = Laying->CastOfAVolley(UseNumber))
		{
			Zone->ItsVolleysSweeps = Which->Volley->Sweeps;
		}
	}

	// AND THE GROUND CARRIES THE SKILL'S CURSE, IF IT NAMES ONE. The Wand's
	// Foul Wake: "the ground you fled burns for 6 seconds and strips the Demonic
	// resistance of anything that walks into it". Set after spawning rather than
	// passed in, because `SpawnAlong` already takes seven arguments and only one
	// zone in the game wants these.
	//
	// THE FIRST NAMED EFFECT ONLY. No row leaves ground carrying two, and a zone
	// holds one.
	if (Zone)
	{
		// ONLY THE SKILL'S OWN GROUND. A zone a row gives a skill that names a curse -- a Debuff spell -- does
		// not carry it; the row's sentence says a zone, and the curse is the skill's.
		const TArray<FGameplayTag> Named = NamedEffectTags();
		if (bTheSkillsOwnGround && !Named.IsEmpty())
		{
			Zone->AlsoApply(Named[0], AppliedEffectSeconds(Named[0]),
							Params.EffectMagnitude, DamageTypeName());
		}

		// AND IT MAY HEAL WHOEVER LEFT IT. The Fist's Blood Pyre: "standing in
		// your own pyre does you no harm and DOUBLES YOUR HEALTH REGENERATION."
		// Told to the zone rather than passed to `SpawnAlong` for the reason the
		// effect above gives: that function already takes seven arguments and
		// one row in the sheet wants this.
		//
		// A PERCENT OF NORMAL TURNED INTO A MULTIPLIER HERE, so the sheet reads
		// 200 for "doubles" and the zone holds 2. Every other row states none and
		// the zone keeps its scale of one.
		if (bTheSkillsOwnGround && Params.OwnGroundRegenPercent > 100.0f)
		{
			Zone->AlsoHealItsOwner(Params.OwnGroundRegenPercent / 100.0f);
		}

		// AND IT DRAWS WHOEVER STANDS IN IT TOWARD ITS CENTRE, for a row stating `GroundPullSpeed`: the Void Staff's
		// Gravity Well, 2026-12-21. ONLY THE SKILL'S OWN GROUND, as the two above. Merged casts carry nothing over: the
		// newest patch is the one left standing, and it is this one.
		// AND WHAT A ROW ADDS TO THAT (`GroundDrawsMetresPerSecondStat`, Dent, 2026-12-23).
		const float DrawsCmPerSecond =
			Params.GroundPullCmPerSecond + FromWornRows(GroundDrawsMetresPerSecondStat) * 100.0f;
		if (bTheSkillsOwnGround && DrawsCmPerSecond > 0.0f)
		{
			Zone->PullEnemiesAt(DrawsCmPerSecond);
		}

		// AND WHAT THREE MORE ROWS OF THE VOID'S ENCHANTMENTS GIVE THE SKILL'S OWN GROUND (2026-12-23): it is wider, it follows
		// the aim, and it closes as it ends.
		if (bTheSkillsOwnGround)
		{
			Zone->WidenTo(WidensToCm);
			// AND ITS OWN LOOK, as wide as it is by now: the well, in streams of slime that run to its hole, and small arms on whoever it slows (2026-12-30).
			// ONLY GROUND THAT DRAWS ENEMIES IN: Smoke Bomb gives its own cloud its look itself (`ShowTheCloud`).
			if (DrawsCmPerSecond > 0.0f && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::LeftBehind))
			{
				Zone->ShowItsCurse();
				ShowTheZoneAsItsOwn(*Zone, FVector::ZeroVector);
				// NOT UNDER THE AXIS: its floor turns round the spear, and its own look lays it.
				if (LooksAs() != FName(FCataclysmVoidSpearLook::UltimateRow))
				{
					Zone->LieAs(ECataclysmFloorKind::Streams);
				}
			}
			if (const float FollowsCm = FromWornRows(GroundFollowsAimStat) * 100.0f; FollowsCm > 0.0f)
			{
				Zone->FollowTheAimAt(FollowsCm, ScaledRangeCm());
				// AND THE SLIME FLOWS AFTER IT. BY VALUE, as what it does at its end: the skill's use is over long before.
				if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Follows))
				{
					Zone->AsItFollows = [Caster = TWeakObjectPtr<AActor>(Self), Looks = LooksAs(), Type = TypeItsEffectsAreDrawnAs()](const FVector& Was, const FVector& Is)
					{
						// FROM WELL BEHIND IT TO ITS HOLE'S RIM, now on this side of its way and now on that.
						constexpr double BehindCm = 300.0, RimCm = 90.0, BesideCm = 85.0;
						const FVector Way = (Is - Was).GetSafeNormal2D();
						const FVector Beside = (Way ^ FVector::UpVector) * FMath::FRandRange(-BesideCm, BesideCm);
						FCataclysmVisualPlace Place;
						Place.At = Is - Way * BehindCm + Beside;
						Place.Toward = Is - Way * RimCm + Beside * 0.5;
						FCataclysmSkillVisuals::Play(Caster.Get(), Looks, ECataclysmVisualMoment::Follows, Type, Place);
					};
				}
			}
			const float ClosesCm = AreaFromWornRowsCm(GroundClosesWithinMetresStat);
			const float ClosesPercent = FromWornRows(GroundClosesPercentStat);
			if (ClosesCm > 0.0f && ClosesPercent > 0.0f)
			{
				// WITH THE FIGURES OF THIS USE, since the skill has long ended, or gone, when its ground does.
				FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::Area();
				Delivery.CritChancePercent = CritChancePercent;
				Delivery.Skill = this;
				Delivery.UseNumber = UseNumber;
				Delivery.CastBy = FreeRepeatCastBy;
				Zone->AsItEnds = [Caster = TWeakObjectPtr<AActor>(Self), Tags = SkillTags, Delivery, ClosesCm, DrawnAs = TypeItsEffectsAreDrawnAs(),
								  ClosesPercent](const FVector& Middle)
				{
					AActor* const By = Caster.Get();
					if (!By || UCataclysmSkillEffects::IsDead(By))
					{
						return;
					}
					// SLIME JUMPS OUT AS THE TEETH MEET, as far as it strikes.
					FCataclysmSkillVisuals::PlayForAnyStrike(By, ECataclysmVisualMoment::Blast, Middle, Middle, ClosesCm, /*Body=*/nullptr, DrawnAs);
					for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(By->GetWorld(), By, Middle, ClosesCm))
					{
						if (IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each))
						{
							UCataclysmSkillEffects::ApplyHit(By, Each, ClosesPercent, Tags, Delivery);
						}
					}
				};
				// AND IT IS SEEN TO CLOSE, as wide as it strikes, and is shut as it does.
				if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Finish))
				{
					constexpr float SeenBeforeSeconds = 0.6f;
					Zone->ShowItClosing(SeenBeforeSeconds, [Caster = TWeakObjectPtr<AActor>(Self), Looks = LooksAs(), Type = TypeItsEffectsAreDrawnAs(), ClosesCm](const FVector& Middle, float InSeconds)
					{
						FCataclysmVisualPlace Place;
						Place.At = Middle;
						Place.Toward = Middle;
						Place.RadiusCm = ClosesCm;
						Place.Seconds = InSeconds;
						const AActor* const By = Caster.Get();
						return By ? FCataclysmSkillVisuals::BeginStanding(*By, Looks, Type, ECataclysmVisualMoment::Finish, Place) : TArray<TWeakObjectPtr<UObject>>();
					});
				}
			}
		}

		// AND IT LAYS THE AILMENT THE ROW NAMES FOR ITS GROUND, on whoever stands in it, each sweep, through the zone's
		// own ailment (`ACataclysmGroundZone::OwnAilment`) at that ailment's ordinary figures. The War Greatsword's
		// Sundering Throw (issue #2972): "Enemies that walk over the embedded sword take bleed damage". ONLY THE SKILL'S
		// OWN GROUND, as the curse above. AFTER THE ROW'S OWN-AILMENT STAT IN `LeaveAZoneFor`, so a row that names one
		// is what the zone lays; for a War skill the two name the same bleed.
		if (bTheSkillsOwnGround && !Params.GroundAilment.IsEmpty())
		{
			if (const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Params.GroundAilment))
			{
				Zone->OwnAilment = FName(Kind->Ailment);
			}
		}
	}

	return Zone;
}

ACataclysmGroundZone* UCataclysmSkillTemplate::LeaveAZoneFor(
	AActor* ZoneOwner, const FVector& Start, const FVector& End, float RadiusCm, float Seconds, float PerSweep,
	const FGameplayTagContainer& SkillTags, FName HandedDamageType, FName AilmentOfType, const UGameplayAbility* LeftBy,
	FName DrawnAsType, FName MergesAs, TSharedPtr<FCataclysmOneCastsSweeps> OneCast)
{
	if (!ZoneOwner)
	{
		return nullptr;
	}
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(ZoneOwner);

	// FOR THE SHARE OF ITS STATED TIME A ROW LEAVES IT, and with every earlier area ended first when the character
	// may hold only one. Ruled 2026-10-06.
	EndEarlierPersistentAreasIfOnlyOne(ZoneOwner, AbilitySystem, SkillTags, OneCast.Get());
	// THE PATCH IT MERGES INTO, FOUND BEFORE IT IS LAID and after the earlier areas are ended, so under "only one
	// persistent AOE" there is nothing left to merge with. Ruled 2026-12-06.
	ACataclysmGroundZone* const MergesInto =
		ACataclysmGroundZone::LiveZoneToMergeInto(ZoneOwner, MergesAs, Start, End, OneCast.Get());
	ACataclysmGroundZone* Zone = ACataclysmGroundZone::SpawnAlong(
		ZoneOwner, Start, End, RadiusCm,
		Seconds * PersistentAreaDurationMultiplier(AbilitySystem, SkillTags), PerSweep,
		/*bBurnsEveryone=*/false, HandedDamageType, DrawnAsType);

	// LAID WHOLE AS THE NEWEST CAST, THEN GROWN OVER THE PATCH IT MERGES INTO, which it removes. Ruled 2026-12-06: the
	// newest cast's figures, chances, credited row and drawing carry over, and its timer is the newest cast's.
	if (Zone)
	{
		Zone->MergesAs = MergesAs;
		Zone->OneCastsSweeps = OneCast;
		Zone->TakeOverFrom(MergesInto);
	}

	// AND THE SKILL THAT LEFT IT, which every sweep names. Issue #1585. Null for a zone no skill left.
	// AND ITS TAGS, which the zone keeps for when the skill has gone and which its own ailment carries. Issue #2683.
	// ONLY WHEN A SKILL LEFT IT: a minion's chaos pool is handed the minion's type tags to read its rows with, and no
	// skill left it, so it keeps none.
	if (Zone)
	{
		Zone->SkillThatLeftIt = LeftBy;
		if (LeftBy)
		{
			Zone->SkillTagsItWasLeftWith = SkillTags;
			// AND ITS ROW AND ITS LEVEL FACTOR, read now, while the skill is there. Issue #2764, slice 2a: every sweep
			// credits the row and, on a creature, is multiplied by the factor (F2). See `ACataclysmGroundZone`.
			Zone->SkillRowItWasLeftWith = UCataclysmSkillLevels::RowThatLevels(LeftBy);
			Zone->LevelFactorOnCreatures = static_cast<float>(UCataclysmSkillLevels::LevelFactorOf(LeftBy));
			// AND THE SKILL'S AILMENT CHANCES, asked now with its tags, as a blow stamps them. Issue #3098, Part 4(a).
			Zone->ChancesItCarries = UCataclysmAilments::ChancesFor(AbilitySystem, SkillTags);
		}
	}

	// AND WHAT A ROW ADDS TO EVERY SWEEP: more for each enemy inside, and a slow. Ruled 2026-10-06.
	if (const UCataclysmAbilitySystemComponent* ZoneAsking =
			Zone ? Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem) : nullptr)
	{
		Zone->MorePerEnemyInsidePercent = ZoneAsking->StatForSkill(FName(UCataclysmDamageCalculation::ZoneDamagePerEnemyInsideStat), SkillTags, 0.0f);
		Zone->SlowsThoseInsidePercent = ZoneAsking->StatForSkill(FName(UCataclysmDamageCalculation::ZoneSlowPercentStat), SkillTags, 0.0f);
		// AND A STAGGER ON ENTRY, AND THE AILMENT OF THE SKILL'S OWN DAMAGE TYPE: burn for a Demonic skill, bleed for a
		// War one, nothing for any other. Ruled 2026-10-06.
		Zone->bStaggersThoseEntering = ZoneAsking->StatForSkill(FName(UCataclysmDamageCalculation::ZoneStaggersOnEntryStat), SkillTags, 0.0f) > 0.0f;
		if (ZoneAsking->StatForSkill(FName(UCataclysmDamageCalculation::ZoneAppliesOwnAilmentStat), SkillTags, 0.0f) > 0.0f)
		{
			Zone->OwnAilment = UCataclysmAilments::AilmentOfDamageType(AilmentOfType);
		}
		// AND WHETHER IT REACHES THE CHARACTER WHO LEFT IT: its damage under one row, its effects under another.
		// The owner's decision of 2026-10-06.
		Zone->bAlsoDamagesItsOwner = ZoneAsking->StatForSkill(FName(UCataclysmDamageCalculation::ZoneDamagesItsOwnerStat), SkillTags, 0.0f) > 0.0f;
		Zone->bAlsoLaysItsEffectsOnItsOwner = ZoneAsking->StatForSkill(FName(UCataclysmDamageCalculation::ZoneAppliesEffectsToOwnerStat), SkillTags, 0.0f) > 0.0f;
		// AND WHETHER IT FOLLOWS THE CHARACTER WHO LEFT IT, at a percent of their walking speed. Ruled 2026-10-06.
		Zone->FollowItsOwnerAt(ZoneAsking->StatForSkill(FName(UCataclysmDamageCalculation::ZoneFollowsOwnerPercentStat), SkillTags, 0.0f));
	}

	if (Zone)
	{
		// AND ITS FIRST SWEEP MAY DEAL LESS. Issue #1686: "Persistent AOE zones
		// deal 20%-35% less damage on initial placement", read as the first
		// sweep because a zone deals nothing at the instant it is placed. Asked
		// here, with the skill's tags, for the reason the tick itself is priced
		// here: a zone outlives the skill that left it.
		if (const UCataclysmAbilitySystemComponent* Asking =
				Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			const float FirstSweepShare = Asking->StatForSkill(
				FName(UCataclysmDamageCalculation::ZoneFirstSweepDamageStat),
				SkillTags,
				UCataclysmDamageCalculation::NormalZoneFirstSweepDamage);
			Zone->DealsOnItsFirstSweep(PerSweep * FMath::Max(0.0f, FirstSweepShare) / 100.0f);
		}
	}

	return Zone;
}

float UCataclysmSkillTemplate::AddedHealthCostPercent(
	const UAbilitySystemComponent* AbilitySystem,
	const FGameplayTagContainer& SkillTags)
{
	using Resource = UCataclysmClassResourceAttributeSet;
	const FGameplayAttribute Added = Resource::GetAddedHealthCostAttribute();

	// AN ABILITY SYSTEM WITHOUT THE SET PAYS NOTHING EXTRA. Every player carries
	// the class resource set; an enemy's ability system does not, and an enemy
	// using a skill goes through this same function.
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Added))
	{
		return 0.0f;
	}

	// ASKED FOR RATHER THAN READ, WITH THE SKILL'S OWN TAGS. Issue #947. The
	// attribute is worked out with no skill in hand, so a modifier requiring a
	// tag is missing from it and three authored enchantments were dropped in
	// silence: "Using your ultimate ability drains 20%-40% of your maximum HP",
	// "Melee skills cost 5%-10% of your maximum HP to use" and "Summoned minions
	// cost 10%-20% of your maximum HP to summon".
	//
	// The attribute is already floored at zero by the set's PreAttributeChange,
	// so this guards only against a value written before that ran -- and against
	// a negative the pipeline could produce, which the attribute's clamp never
	// sees.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const float FromAttribute = AbilitySystem->GetNumericAttribute(Added);
	return FMath::Max(0.0f, Asking
		? Asking->StatForSkill(FName(TEXT("added_health_cost")), SkillTags,
							   FromAttribute)
		: FromAttribute);
}

const TCHAR* UCataclysmSkillTemplate::HealthCostSuppressedStat =
	TEXT("health_cost_suppressed");

const TCHAR* UCataclysmSkillTemplate::ManaPoolBecomesHealthStat =
	TEXT("mana_pool_becomes_health");

bool UCataclysmSkillTemplate::HealthCostIsSuppressed(
	const UAbilitySystemComponent* AbilitySystem)
{
	using Resource = UCataclysmClassResourceAttributeSet;
	const FGameplayAttribute Flag = Resource::GetHealthCostSuppressedAttribute();

	// THE SAME FIRST GUARD AS THE TWO READERS ABOVE: an enemy's ability system
	// carries no class resource set, and an enemy using a skill goes through
	// the same cost function.
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Flag))
	{
		return false;
	}

	// AND THEN ASKED FOR RATHER THAN READ, WHICH THE TWO ABOVE DO NOT DO. The
	// Last Drop's row carries a health condition, so this attribute holds zero
	// even for a character holding the option; reading it would suppress
	// nothing, for ever, with nothing at run time reporting it. Issue #1051.
	//
	// NO SKILL TAGS AND NO COST IN HAND. The option applies to every skill,
	// and passing the cost would be circular: this is what decides whether
	// there is a cost at all.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Asking)
	{
		return false;
	}

	// ANY VALUE ABOVE ZERO IS YES, which is how every other flag stat in the
	// project is read.
	return Asking->StatForSkill(FName(HealthCostSuppressedStat),
								FGameplayTagContainer(), 0.0f) > 0.0f;
}

bool UCataclysmSkillTemplate::ManaPoolBecomesHealth(
	const UAbilitySystemComponent* AbilitySystem)
{
	// ASKED FOR RATHER THAN READ OFF THE ATTRIBUTE, the same way its
	// neighbour above is. The row carries no condition today, so both routes
	// give the same answer; asking means a later row that does carry one is
	// not dropped in silence.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Asking)
	{
		return false;
	}

	// ANY VALUE ABOVE ZERO IS YES, which is how every other flag stat in the
	// project is read.
	return Asking->StatForSkill(FName(ManaPoolBecomesHealthStat),
								FGameplayTagContainer(), 0.0f) > 0.0f;
}

float UCataclysmSkillTemplate::AddedHealthCostOfCurrentPercent(
	const UAbilitySystemComponent* AbilitySystem,
	const FGameplayTagContainer& SkillTags)
{
	using Resource = UCataclysmClassResourceAttributeSet;
	const FGameplayAttribute Added =
		Resource::GetAddedHealthCostOfCurrentAttribute();

	// THE SAME TWO GUARDS AS THE READER ABOVE, and for the same reasons: an
	// enemy's ability system carries no class resource set, and the attribute
	// is already floored at zero when it is written. Issue #986.
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Added))
	{
		return 0.0f;
	}

	// AND ASKED FOR WITH THE SKILL'S TAGS, the same as the reader above. Issue
	// #947. "Strike skills cost 5%-10% of your current HP to use" is the row
	// that needs it, and it is scoped to Type.Strike.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const float FromAttribute = AbilitySystem->GetNumericAttribute(Added);
	return FMath::Max(0.0f, Asking
		? Asking->StatForSkill(FName(TEXT("added_health_cost_of_current")),
							   SkillTags, FromAttribute)
		: FromAttribute);
}

void UCataclysmSkillTemplate::PayHealthCost()
{
	// THE BASIC ATTACK PAYS NOTHING, AND IT IS THE ONLY SLOT THAT DOES NOT.
	// Issue #1110.
	//
	// WHY IT IS EXEMPT. The design calls that slot "Automatic and free. It IS
	// weapon damage, which is what makes it the anchor every other slot is
	// measured against." It is the only row of `game/Data/SkillSlots.csv` with a
	// mana cost of zero and the only one with `ManaOnHit`, so it RETURNS
	// resource rather than spending it.
	//
	// AND THE PLAYER CANNOT CHOOSE NOT TO SWING, which is the argument that
	// settles it. `UCataclysmBasicAttack`'s header quotes the design: "The basic
	// attack is on no key. It fires automatically... Nothing the player presses
	// triggers it." `ACataclysmPlayerCharacter` swings it at the weapon's attack
	// speed whenever an enemy is in reach. Every other health cost in the game
	// is paid because a button was pressed.
	//
	// WHAT IT COST BEFORE THIS. The project owner played a Masochist holding
	// Exsanguinate on 2026-08-31, which charges 15% of CURRENT health a skill,
	// and reported: "I used my teleport a few times, then pressed e once, and
	// instantly died. Nothing had hit me." At a Fist's 1.45 swings a second the
	// automatic attack alone took a full health bar to nothing in about six
	// seconds, or killed through accumulated debt in under five with The
	// Reckoning. Nothing on screen showed either.
	//
	// ALL HEALTH COSTS AND NOT ONLY THE ADDED ONES, decided by the project owner
	// on 2026-08-31. Blood Pyre is the one skill that states a health cost of
	// its own and it is not a basic attack, so nothing is lost today; the rule
	// is written for whatever weapon row states one next.
	//
	// BEFORE THE ABILITY SYSTEM IS EVEN LOOKED UP, because this decides nothing
	// about the character. `Slot` is stamped onto the ability by
	// `UCataclysmAbilitySystemComponent::GiveAbilityInSlot` when it is granted.
	if (GetDesignedSlot() == ECataclysmAbilitySlot::BasicAttack)
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Avatar());
	if (!AbilitySystem)
	{
		return;
	}

	// THE CHECK ON THE SKILL'S OWN COST USED TO BE THE FIRST LINE OF THIS
	// FUNCTION AND CANNOT BE ANY MORE. Issue #970. A character with a point in
	// the Masochist's Deeper Cuts node pays health for EVERY skill, including
	// the ones that state no cost of their own -- which is every skill in the
	// game except Blood Pyre. Returning early on the skill's own figure would
	// have made that node do nothing at all.

	// A PERCENT OF CURRENT HEALTH, NOT OF MAXIMUM, because Blood Pyre says so:
	// "paying 8% of your current health". That is what makes it self-limiting --
	// each cast costs less than the last, so it cannot kill the caster.
	const float Current = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float OwnPercent = FMath::Max(0.0f, Params.HealthCostPercent);

	// AND THE CHARACTER'S OWN ADDED SHARE OF CURRENT HEALTH JOINS IT, which is
	// what the Masochist's Exsanguinate keystone grants: "Every skill costs an
	// additional 15% of your current health". Issue #986.
	//
	// SUMMED WITH THE SKILL'S OWN PERCENTAGE BEFORE EITHER IS TAKEN, rather
	// than charged one after the other. Two shares of current health applied in
	// turn would compound -- the second would be a share of what the first left
	// -- and the design says "an additional 15%", which is a sum.
	//
	// AND THE SHARE THIS CAST PAID INSTEAD OF ITS MANA, SUMMED THE SAME WAY.
	// Issues #1820 and #41. The dungeon floor rule `Famine_Desperate_Measures`:
	// "your skills cost 5% of your current Health to cast instead of Mana."
	// READ FROM WHAT `ApplyCost` RECORDED, not asked again: that cast's mana has
	// been paid by now, and a cast that took the character below the threshold
	// paid in mana and owes no health for it.
	//
	// IT IS A HEALTH COST LIKE THE OTHERS HERE, so everything that asks about a
	// health cost sees it -- the Fervour it fills, the window after paying one,
	// and a suppression that makes skills cost no health. Ruled under the project
	// owner's delegation: the row makes the cast cost health, and it does not say
	// that cost is unlike any other.
	//
	// AND WHAT AN ULTIMATE USED WITH TOO LITTLE FERVOUR PAYS FOR EACH ONE MISSING, Sanguine Ledger's 1%, summed the same way.
	const float FromCurrentPercent = OwnPercent
		+ AddedHealthCostOfCurrentPercent(AbilitySystem, SkillTags)
		+ ManaCostPaidAsHealthPercentThisCast()
		+ FervourShortfallThisCast() * HealthPercentForEachFervourShort;

	// FLOORED SO IT LEAVES AT LEAST ONE HEALTH BEHIND. The design states it,
	// and it applies only to this half of the cost. See
	// `LeastHealthAfterCurrentHealthCost` for why it is here at all when the
	// arithmetic nearly guarantees it.
	//
	// AND A MANA COST THIS CHARACTER PAYS FROM HEALTH IS IN IT, since the owner's Masochist tree edit of 2026-12-21: see
	// `CostFromCurrentHealth`.
	const float FromCurrent = CostFromCurrentHealth(AbilitySystem, FromCurrentPercent);

	// AND THE CHARACTER'S OWN ADDED COST, WHICH IS A PERCENT OF MAXIMUM HEALTH
	// AND SO CAN KILL. Issue #970. The two are measured against different things
	// deliberately: `docs/DECISIONS.md` records the project owner drawing that
	// exact distinction, that a share of current health "cannot kill on its own
	// ... it would kill if it were a share of maximum health". Deeper Cuts is
	// written as a share of maximum health.
	const float Maximum = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Added =
		Maximum * AddedHealthCostPercent(AbilitySystem, SkillTags) / 100.0f;

	// AND THE EDICT OF ABSTINENCE'S SHARE OF THE MANA THIS CAST TOOK, AN AMOUNT `ApplyCost` RECORDED. 2026-10-23, G7c.
	// "A quarter of a skill's mana cost is also taken from health." A HEALTH COST LIKE THE OTHERS HERE, ruled: the
	// Fervour it fills, The Last Drop that suppresses it and the Blood Rush window it opens all see it, as they see
	// Desperate Measures' share.
	//
	// AND IT CANNOT KILL AND NEVER REFUSES THE CAST, ruled 2026-10-23 on Desperate Measures and on Path of Exile's
	// Blood Magic ("It is not possible to commit suicide through Blood Magic"). IT IS TAKEN FROM WHAT THE TWO COSTS
	// ABOVE LEAVE, and stops at the last point of health: so it never takes a player below 1, and never turns the
	// added maximum-health cost, which may kill by design, into a death that cost alone would not have been.
	// (A cast that owes this took its cost from the mana pool, so none of that cost was moved onto health.)
	const float AbstinenceOwed = ManaAlsoTakenAsHealthThisCast();
	const float FromAbstinence = FMath::Min(
		AbstinenceOwed,
		FMath::Max(0.0f, Current - LeastHealthAfterCurrentHealthCost - FromCurrent - Added));

	// ADDED, NOT COMPOUNDED. The node says "in addition to any other cost", so
	// the two are summed rather than one being applied to what the other left.
	//
	// AND THE WHOLE OF IT MAY BE SUPPRESSED. Issue #1051. The Masochist's The
	// Last Drop reads "While below 20% health your skills cost no health", and
	// that covers what the skill charges AND what the character adds, which is
	// why it is applied to the sum rather than to either half.
	//
	// ZERO AND NOT A REDUCTION, which is forced rather than chosen: a Less
	// multiplier is floored at -99, so "no health" cannot be written as one.
	//
	// THREE THINGS FOLLOW AND ALL THREE ARE CONSEQUENCES OF THE COST BEING
	// ZERO RATHER THAN SEPARATE RULES. `TakeHealthCost` is guarded on the cost,
	// so a suppressed cost generates no Fervour from spending, defers no health
	// debt, and opens no "after you pay a health cost" window for Blood Rush.
	// Nothing was paid, so none of those happened.
	const float Cost = HealthCostIsSuppressed(AbilitySystem)
		? 0.0f
		: FromCurrent + Added + FromAbstinence;

	// WHAT THIS SKILL JUST COST, AS A SHARE OF MAXIMUM HEALTH. Issue #983. Grand
	// Tithe asks "a skill whose health cost is above 10% of your maximum health",
	// and nothing anywhere recorded what a skill had cost.
	//
	// AGAINST MAXIMUM HEALTH WHATEVER EACH HALF WAS MEASURED AGAINST. The
	// skill's own cost is a share of CURRENT health and the character's added
	// cost is a share of MAXIMUM health; the node asks about maximum, so the
	// total is divided by the maximum here rather than at the far end where the
	// two halves can no longer be told apart.
	//
	// WHATEVER THE COST CAME TO, DELIBERATELY, so a skill that cost nothing
	// records a real zero rather than keeping whatever the last cast recorded.
	// The ability is instanced per actor, so this value outlives the cast that
	// wrote it, and a stale one would hand a free skill the bonus a paid one
	// earned.
	//
	// NO MAXIMUM HEALTH LEAVES IT UNKNOWN. An attribute set that has not been
	// written yet reports zero, and dividing by it would be worse than saying
	// nothing is known.
	LastHealthCostPercentOfMaximum =
		Maximum > 0.0f ? Cost / Maximum * 100.0f : -1.0f;

	TakeHealthCost(AbilitySystem, Cost);

	// AND A CAST UNDER THE EDICT OF ABSTINENCE BREAKS A DIVINE LAW, WHICH WAKES AN ANGELIC WARDEN. 2026-10-23, G7c,
	// ruled: "Abstinence's payment" is a violation, and a violation wakes the nearest standing statue. A CAST THAT OWED
	// THE PRICE, whether or not The Last Drop or the last point of health let any of it be taken: the punished action is
	// spending mana under the Edict, and it was done. HERE AND NOT IN THE GAME MODE: the skill-used notice the game mode
	// hears is sent before this payment and carries no amount, and this is the one place a use pays health. The game
	// mode is found as `UCataclysmAbilitySystemComponent::DungeonBeingWalked` finds it; outside a dungeon there is none.
	if (AbstinenceOwed > 0.0f)
	{
		if (ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld()))
		{
			const AActor* Payer = Avatar();
			Mode->NoteDivineLawViolated(Payer ? Payer->GetActorLocation() : FVector::ZeroVector);
		}
	}

	// AND CASTING AT ALL MAY GRANT FERVOUR, WHATEVER IT COST. Issue #1051.
	// The Masochist's The Last Drop reads "While below 20% health your skills
	// cost no health, and every skill you cast grants 10 Fervour."
	//
	// OUTSIDE `TakeHealthCost`'S BRANCH, AND IT HAS TO BE. That one is guarded on
	// the cost being above zero, and this option's OTHER clause makes the cost
	// zero, so a grant inside it would never fire for the one character that
	// has the option. The node also says "every skill", which includes the
	// ones that state no cost at all -- every skill in the game but Blood Pyre.
	//
	// A DIFFERENT RULE FROM THE FERVOUR A COST GENERATES, which is charged
	// inside that branch by `GainFromHealthCost` and is a share of the health
	// spent. This is a flat count for the act of casting. A character holding
	// The Last Drop gets this one and not that one, because it spends nothing.
	//
	// ITS RETURN VALUE IS DROPPED. Zero is the answer for every character in
	// the game without that capstone option, and it is returned for tests.
	UCataclysmFervour::GainForCast(AbilitySystem);
}

float UCataclysmSkillTemplate::CostFromCurrentHealth(const UAbilitySystemComponent* AbilitySystem, float Percent) const
{
	const float Health = AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());

	// FIRST AND WHOLE, A MANA COST THIS CHARACTER PAYS FROM HEALTH: Water to Blood and the enchantments that move a cost onto
	// health, "a health cost like any other". The owner's Masochist tree edit of 2026-12-21, change 11 and question 4.
	//
	// CUT ONLY WHEN SOMETHING TOOK HEALTH AFTER `CheckCost` ALLOWED THE USE, so that it never takes the last of it. Final
	// Curse does: it takes 5% of maximum health when the use is announced, which is before this.
	const float Moved = FMath::Min(ManaCostMovedOntoHealthThisCast(),
		UCataclysmHealthDebt::LargestCostTakenFrom(AbilitySystem, Health - LeastHealthAfterCurrentHealthCost));

	// THEN THE SHARES OF CURRENT HEALTH, OF WHAT THAT LEAVES. The part of it that is owed is not gone yet, so it counts.
	const float Owed = UCataclysmHealthDebt::AmountDeferred(Moved, UCataclysmHealthDebt::DeferredSharePercent(AbilitySystem));
	const float Left = FMath::Max(0.0f, Health - (Moved - Owed));
	return Moved + FMath::Min(Left * Percent / 100.0f, FMath::Max(0.0f, Left - LeastHealthAfterCurrentHealthCost));
}

void UCataclysmSkillTemplate::PayTheCostMovedOntoHealth(UAbilitySystemComponent* AbilitySystem)
{
	if (!AbilitySystem)
	{
		return;
	}
	const float Cost = HealthCostIsSuppressed(AbilitySystem)
		? 0.0f
		: CostFromCurrentHealth(AbilitySystem, FervourShortfallThisCast() * HealthPercentForEachFervourShort);

	// AND THIS IS WHAT THE SKILL COST, for its blows that ask, as `PayHealthCost` records it for a use.
	const float Maximum = AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	LastHealthCostPercentOfMaximum = Maximum > 0.0f ? Cost / Maximum * 100.0f : -1.0f;
	if (Cost > 0.0f)
	{
		TakeHealthCost(AbilitySystem, Cost);
	}
}

void UCataclysmSkillTemplate::TakeHealthCost(UAbilitySystemComponent* AbilitySystem, float Cost)
{
	const float Current = AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float Maximum = AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());

	// PART OF IT MAY NOT BE TAKEN YET. Issue #991. The Masochist's
	// Deferred Payment node reads "10% per point of the health a skill costs
	// is not taken when the skill is used. It is taken 3 seconds later."
	//
	// A SHARE OF THE WHOLE COST, not of one half of it. The node says "the
	// health a skill costs", which is the total the character was about to
	// pay, whichever pool each part of it was measured against.
	//
	// ZERO FOR A CHARACTER WITHOUT THE NODE, so `Immediate` is the whole cost
	// and nothing below this line behaves differently for anybody else.
	const float DeferredByShare = UCataclysmHealthDebt::AmountDeferred(
		Cost, UCataclysmHealthDebt::DeferredSharePercent(AbilitySystem));

	// AND WHAT IS LEFT MAY BE MORE THAN THE CHARACTER CAN PAY, IN WHICH CASE
	// THE REST IS OWED RATHER THAN FATAL. Issue #1069. The Masochist's Rock
	// Bottom reads "A health cost can never reduce you below 1 health; anything
	// you cannot pay becomes health debt instead."
	//
	// A DIFFERENT THING FROM THE DEFERRED SHARE ABOVE, though both end up as
	// debt. That share is decided BEFORE the charge, as a percentage the node
	// states; this is whatever is left over AFTER it, which depends on how much
	// health the character has at this instant. A character can have both.
	//
	// AGAINST THE SAME FLOOR THE SKILL'S OWN SHARE ALREADY OBEYS, which is what
	// makes the option's first clause true of the WHOLE cost rather than of
	// half of it. The share of current health is already floored; the added share
	// of maximum health is not, and the design allows it to kill a character who
	// does not hold this option.
	//
	// ZERO FOR EVERY CHARACTER WITHOUT THE OPTION, and zero for one holding it
	// that can afford the charge, which is the ordinary case.
	const float Unpayable =
		UCataclysmHealthDebt::UnpayableBecomesDebt(AbilitySystem)
			? UCataclysmHealthDebt::AmountUnpayable(
				  Cost - DeferredByShare, Current,
				  LeastHealthAfterCurrentHealthCost)
			: 0.0f;

	const float Deferred = DeferredByShare + Unpayable;

	// A CHARACTER THAT TAKES NO DAMAGE IS NOT KILLED BY WHAT ITS OWN SKILL COSTS, 2026-12-22: the cost leaves it 1 health.
	// Nothing Stops It leaves its holder 1 health and uses the Ultimate at once, so without this an Ultimate that costs a
	// share of maximum health would kill the character it saves.
	const UCataclysmAbilitySystemComponent* Payer = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const float Immediate = Payer && Payer->IsDamageImmune()
		? FMath::Min(Cost - Deferred, FMath::Max(0.0f, Current - LeastHealthAfterCurrentHealthCost))
		: Cost - Deferred;

	// AND THE LOG SAYS WHAT A SKILL CHARGED, WHICH IT DID NOT UNTIL ISSUE #1112.
	//
	// WHY THIS LINE EXISTS. On 2026-08-31 the project owner reported losing
	// about 2,500 health the instant they pressed one key, and nothing anywhere
	// could say which skill ran or what it charged. Working out the two health
	// cost faults before this one -- issues #1107 and #1110 -- each took reading
	// a save file, two data tables and the design document, and neither reading
	// could answer this one.
	//
	// AT `Log` AND NOT `Verbose`, unlike the rest of this file's messages. A
	// health cost is rare enough to be worth a line: only a Masochist pays one
	// at all, and only when a skill is used. `UCataclysmHealthDebt`'s per-cast
	// bookkeeping stays at `Verbose` for the opposite reason.
	//
	// IT NAMES THE SKILL AND THE SLOT, because which of the two is wrong is the
	// question. A cost that is right for the skill and wrong for the slot is a
	// different fault from a cost that is simply too large.
	//
	// PAST THE `Cost > 0` BRANCH BELOW ON PURPOSE, so a skill that charged
	// nothing says so rather than being silent. "It cost nothing" and "nothing
	// ran" look identical in a log otherwise, and telling them apart is most of
	// the work of answering a report like the one above.
	// THE SLOT AS ITS TAG RATHER THAN AS A NUMBER, because a log a person reads
	// should not need the enum in front of them. `CataclysmAbilitySlots::Tag`
	// answers `Slot.Aura` and the like, and is the same lookup the skill bar and
	// the enchantment scoping use.
	UE_LOG(LogCataclysm, Log,
		   TEXT("%s in %s cost %.1f health: %.1f taken now, %.1f deferred. "
				"Health %.1f of %.1f."),
		   *SkillName, *CataclysmAbilitySlots::Tag(Slot).ToString(),
		   Cost, Immediate, Deferred, Current, Maximum);

	if (Cost > 0.0f)
	{
		// THE BRANCH IS ON THE WHOLE COST AND THE WRITE IS ON WHAT IS TAKEN
		// NOW, and the two differ once any of it is deferred. A character
		// deferring the whole cost still generates Fervour and still opens the
		// window below, because it has still committed to the cost.
		if (Immediate > 0.0f)
		{
			AbilitySystem->ApplyModToAttribute(
				UCataclysmVitalAttributeSet::GetHealthAttribute(),
				EGameplayModOp::Additive, -Immediate);
		}

		// AND PAYING WHILE SOMETHING IS ALREADY OWED PUSHES THAT DEBT OUT.
		// Issue #995. Rolling Debt: "Paying a health cost while one is still
		// owed extends the delay on what is owed by 0.5 seconds per point."
		//
		// BEFORE THE LINE BELOW, WHICH IS THE WHOLE ORDERING QUESTION. `Defer`
		// adds this cast's own deferral to what is owed, so asking afterwards
		// whether anything was owed would answer yes for the first debt of a
		// fight and let it extend itself. Asked here, "still owed" means owed
		// before this payment, which is what the node says.
		//
		// NOTHING HAPPENS FOR A CHARACTER WITHOUT THE NODE, and nothing happens
		// with no debt outstanding, which is every character in the game today
		// except a Masochist a few seconds into a fight.
		UCataclysmHealthDebt::ExtendForPaymentWhileOwing(AbilitySystem);

		// AND WHAT WAS NOT TAKEN IS OWED. Nothing happens for a character
		// without the node, whose deferred share is zero.
		UCataclysmHealthDebt::Defer(AbilitySystem, Deferred);

		// AND THE COST FILLS FERVOUR. Issue #954. The Masochist's starting node
		// states two ways in and this is the second: "1 per 1% of maximum health
		// spent as an ability cost". A character with no generator has a rate of
		// zero and this costs it nothing.
		//
		// HERE RATHER THAN WHERE HEALTH CHANGES, because a cost and a wound are
		// different things to this tree. Separate nodes increase each of the two
		// rates, and two keystones trade one against the other, so a hook that
		// only saw "health went down" could not tell them apart.
		//
		// A SHARE OF CURRENT HEALTH BUT MEASURED AGAINST MAXIMUM. The cost is
		// what the skill charges and the design writes Fervour generation as a
		// share of MAXIMUM health, so a character at low health pays less and
		// generates proportionally less. Both readings are consistent.
		UCataclysmFervour::GainFromHealthCost(AbilitySystem, Cost);

		// AND THE COST OPENS A WINDOW A PASSIVE NODE CAN READ. Issue #962. Blood
		// Rush grants "+2% increased damage per point for 2 seconds after you
		// pay a health cost", and nothing on the character remembered that
		// anything had happened at all.
		//
		// INSIDE THIS BRANCH, so a cost that came to nothing opens nothing. A
		// skill with no health cost returned at the top of this function; what
		// this guards is the remaining case, a character on so little health
		// that the percentage rounds away.
		//
		// THIS IS THE ONLY CALLER. A second place that charges health would have
		// to call it too, and the failure if it did not would be silent: the
		// node would simply never fire.
		if (UCataclysmAbilitySystemComponent* Cataclysm =
				Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			// AND A COST PAID SOON AFTER THE LAST ONE BUILDS A STACK. Issue
			// #1002. Sanguine Momentum: "Each health cost paid within 3 seconds
			// of the last grants a stack, up to 5 stacks."
			//
			// BEFORE THE LINE BELOW, WHICH IS THE WHOLE ORDERING QUESTION.
			// `NoteHealthCostPaid` on the component moves the timestamp to now,
			// and this reads how long ago the PREVIOUS payment was. Called
			// afterwards, every payment would be nought seconds after itself and
			// the first health cost of a fight would grant a stack.
			UCataclysmStacks::NoteHealthCostPaid(Cataclysm);

			// AND HOW MUCH IT TOOK, because one authored row restores THAT
			// AMOUNT as mana rather than a fraction of a pool. `Cost` is the
			// same figure `GainFromHealthCost` above reads, so the Fervour a
			// cost grants and the mana a cost restores cannot disagree about
			// what the cost was.
			// AND FOR WHICH SKILL, whose own cooldown Blood Tithe leaves alone.
			Cataclysm->NoteHealthCostPaid(Cost, GetDesignedSlot());
		}
	}
}
