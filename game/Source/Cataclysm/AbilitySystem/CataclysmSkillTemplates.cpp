// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillTemplates.h"

#include "AbilitySystem/CataclysmRowAreas.h"
#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
// For Blood Frenzy's count of bleeding enemies, by the tag the Bleed row grants (W10, issue #2972).
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmDetonation.h"
#include "AbilitySystem/CataclysmStruckOnce.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystem/CataclysmRegeneration.h"
// For a buried axe's row, captured when it is thrown. Issue #2764, slice 2a.
#include "Character/CataclysmSkillLevels.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmFreefall.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
// The bodies a trade fits into each other's places. Issue #2792.
#include "Components/PrimitiveComponent.h"
// For the allies inside a point-blank skill's area, struck for a share of its blow. Ruled 2026-10-15.
#include "AbilitySystem/CataclysmAreaShareOnAllies.h"
// For the one attack speed every rack is paced by, after slows. The Ravager tree rework of 2026-11-24.
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmDeployableSelfBlast.h"
// For the axe a Harrower leaves in what it hits, which tears free when
// that creature dies and buries itself in the next. Issue #37.
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmLodgedWeapon.h"
// The mesh a thrown weapon draws, and where it sits on its projectile. The owner, 2026-12-09.
#include "Engine/StaticMesh.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "AbilitySystem/CataclysmChorus.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
// For handing a lasting charge's movement to UCharacterMovementComponent, so
// the character has a real velocity and the camera follows it every frame
// rather than ten times a second. Issue #1169.
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "AbilitySystem/CataclysmRisingCurse.h"
// For the greatsword Buried Fire leaves standing in the ground. Issue #1141.
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmShotModels.h"
// For binding the line a fired Skewer pinned. Issue #2580, ruled 2026-11-17.
#include "AbilitySystem/CataclysmPinnedLine.h"
// For the attack speed a rack of axes is thrown at. Issue #37.
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// For the Fervour a self buff scaling by it follows. Issue #2885, N7.
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
// For which flicker counts the deaths during it. Issue #2885, N10.
#include "AbilitySystem/CataclysmKillFervour.h"
#include "AbilitySystem/CataclysmCommand.h"
// For the remains a raise stands on and takes its reserve from.
#include "AbilitySystem/CataclysmRemains.h"
// For whether a kill's victim was an enemy of the commander's. The same rework.
#include "AbilitySystem/CataclysmTeams.h"
// For what a rack's spawn-less throw resolved to, and the Fervour it earns.
// Issue #1515. `CataclysmSkillEffects.h` only declares the result.
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmFervour.h"
// Whether a hit may inflict an ailment at all, and one character's own Necrosis on another (2026-12-21).
#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmDebuffs.h"
// For the flee step Compel's order asks. Issue #2560.
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmCurseSpread.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmUntilOver.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSwingTiming.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
// Shadow Step's target, the Death line's finishing slice E (2026-11-26).
#include "AbilitySystem/CataclysmShadowImages.h"
// For the drawn mark of a return skill (Echo), 2026-12-12.
#include "AbilitySystem/CataclysmRecallMarker.h"
// For telling a player character's throw from any other, where Cripple is read. Issue #2273.
#include "Character/CataclysmPlayerCharacter.h"
// For a thrall's Compel strike, ordered as a rule's. Issue #783.
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmFloorSourceCharacter.h"
// For which enemy in Sundering Arc is heavily armoured (WAR-GAX-H-6, 2026-12-21).
#include "Dungeon/CataclysmEnemyStrength.h"
// Which floor the run is on, for a wound that must not burst on the next one (2026-12-21).
#include "Dungeon/CataclysmDungeonGameMode.h"
// For the target a minion's brain chooses, which Mercy Stroke's skill enchantment strikes (DTH-SW-H-3).
#include "Character/CataclysmEnemyController.h"
// For Hollow Step's step out of an enemy's body: the capsules' radii (the Death trees' slice C6e).
#include "Components/CapsuleComponent.h"
// For deciding whether a row's Terrain cell names a wall, whose two ends
// differ, or a round kind, whose two ends are the same point.
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmTether.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmTargeting.h"
// For a self buff's taunt at its cast, the War Warhammer's Warcry (issue #2972).
#include "AbilitySystem/CataclysmTaunt.h"
// For drawing the area a self buff's taunt searched, Warcry's cone or circle (WAR-HAM-P-2, 2026-12-12).
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
// For the tag of a key's cooldown, asked before a gadget move begins one (Scrap and Rebuild, 2026-12-21).
#include "AbilitySystem/CataclysmSkillSlots.h"
// For the Saboteur's Fervour on placing a War machine, and the gadget-placed event. Slice C of
// plan_death_and_war.md, 2026-11-24.
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
// For the shots Coil of Embers' row catches (`UCataclysmSelfBuffSkill::CatchShots`).
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
// For which weapon type a planted sword records as being in the ground.
// Issue #1141.
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Items/CataclysmWeaponMeshes.h"
// For telling a player's own flicker from anybody else's (`NoteNobodyLeftToStrike`).
#include "Player/CataclysmPlayerState.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"

namespace
{
	/**
	 * Between how many the Fervour one minion of a skill with these tags reserves is shared for this character NOW: one,
	 * and one more for each `UCataclysmSummonSkill::SummonReserveSharedWithStat` its rows give, Exhume's skill enchantment
	 * (DTH-GAX-U-3, 2026-12-21). A minion already standing keeps what this was as it rose
	 * (`UCataclysmArmyMark::ReserveSharedBetween`).
	 */
	float ReserveSharedBetweenNow(const AActor* Self, const FGameplayTagContainer& SkillTags)
	{
		const UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
		const float More = Theirs
			? FMath::Max(0.0f, Theirs->StatForSkill(FName(UCataclysmSummonSkill::SummonReserveSharedWithStat), SkillTags, 0.0f))
			: 0.0f;
		return 1.0f + More;
	}

	/**
	 * What one minion of this skill reserves for this character, in Fervour.
	 * Issue #1718.
	 *
	 * `Ritualist_keystone_a_kC` Crowned is the node: "Each minion reserves 5
	 * less Fervour, never less than 1."
	 *
	 * THE REDUCTION REACHES EVERY SKILL THAT STATES A RESERVE, because the node
	 * says "each minion" since the owner's decision of 2026-09-16. Until then it
	 * said "Each thrall reserves 25 Fervour rather than 30", and this reached
	 * only a row carrying `Possess`. Five skills state a reserve -- Subjugate
	 * at 30, Summon Imp at 10, and three deployables at 5 -- so the keystone
	 * takes a thrall's to 25, an imp's to 5, and a deployable's to the floor.
	 *
	 * A WAR DEPLOYABLE'S IS READ TOO SINCE ISSUE #1934 (2026-11-25), through
	 * `UCataclysmDeployableSkill::FervourReserveOfKind`, which asks with the
	 * placed machine's own tags as well as the skill's.
	 *
	 * THE ARITHMETIC IS `UCataclysmCommand::ReserveFor` SINCE ISSUE #2787, which
	 * every kind of minion now asks, the ones no skill makes included; this
	 * passes it the row's figure. The paragraphs below are why it is shaped as
	 * it is.
	 *
	 * AND ONLY WHERE THE ROW STATES A RESERVE ABOVE ZERO. A stat that adjusts a
	 * designed figure must not bring the figure into existence: zero means "this
	 * skill reserves nothing", and adding to it would invent a claim the design
	 * never made.
	 *
	 * A POSITIVE NUMBER THAT IS SUBTRACTED, AND IT HAS TO BE. Measured
	 * 2026-09-14: `UCataclysmCombatAttributeSet::PreAttributeChange` ends with
	 * `NewValue = FMath::Max(NewValue, 0.0f)`, so every attribute in that set
	 * that is not named in one of the clauses above it is floored at zero. This
	 * stat was first written as a bonus holding -5, and the floor stored it as
	 * 0: the reserve stayed at 30 and the keystone did nothing. The stat
	 * therefore names the size of the reduction rather than a signed adjustment.
	 * `CataclysmFervourTests.cpp:379` is the existing proof that a direct write
	 * below zero is held at zero.
	 *
	 * FLOORED AT ONE, WHICH THE NODE NOW STATES AND WHICH IS NOT TIDINESS.
	 * `HasRoomForAnotherThrall` reads a reserve of zero or less as "capped by
	 * nothing" and returns true for every thrall, so a reduction reaching the
	 * whole reserve would remove the army limit rather than lower it. Crowned
	 * alone takes a deployable's 5 to zero before the floor.
	 *
	 * @param SharedBetween  between how many the figure is shared, or nought to ask the rows worn now
	 *                       (`ReserveSharedBetweenNow`)
	 */
	float FervourReserveFor(const AActor* Self,
							const FCataclysmSkillShapeParams& Params,
							const FGameplayTagContainer& SkillTags,
							const UGameplayAbility* Skill,
							const AActor* Taken = nullptr,
							int32 RaisedAtStep = 0,
							float SharedBetween = 0.0f)
	{
		// THE SKILL'S LEVEL FIRST, ON ITS STATED FIGURE, AND THE COMMANDER'S REDUCTIONS AFTER. Issue #2802.
		//
		// AND A THRALL'S FIGURE RISES WITH THE RARITY OF THE CREATURE TAKEN, ON THE STATED FIGURE TOO, before the
		// reductions. The owner's ruling of 2026-11-24, "Reserve grows with rarity": the row's figure is a Common's, and
		// `UCataclysmCommand::ThrallReserveScaleFor` scales it. One for anything else: no creature named, a row that does
		// not possess, and a creature that is not a designed one.
		// AND A MINION'S RISES THE SAME WAY WITH THE RARITY IT TAKES FROM THE REMAINS IT IS RAISED ON, Grave Robber's
		// (`UCataclysmRemains::RarityTakenFrom`, 2026-12-21). One for every other minion.
		const float ByRarity = Params.bPossess ? UCataclysmCommand::ThrallReserveScaleFor(Taken)
											   : UCataclysmCommand::ReserveScaleForRarityStep(RaisedAtStep);
		// AND ASKED WITH `Minion.Permanent` WHEN THE ROW MAKES A PERMANENT MINION OR TAKES A THRALL, so the Necromancer's
		// Lighter Bones and Lone Revenant reach that reserve and no other (the Death line's finishing slice B, 2026-11-26).
		const float OnesOwn = UCataclysmCommand::ReserveFor(
			Self, Params.FervourReserve * static_cast<float>(UCataclysmSkillLevels::CostFactorOf(Skill)) * ByRarity,
			UCataclysmNecromancerArmy::TagsOfARaise(SkillTags, Params.bPermanent || Params.bPossess));
		// AND DIVIDED LAST, AFTER EVERY REDUCTION, THE FLOOR AND HIVE MIND'S ADDITION, WHEN A ROW SAYS SO MANY MORE SHARE
		// IT: Exhume's "2 Bone Reapers for the Fervour of one". See `UCataclysmSummonSkill::SummonReserveSharedWithStat`.
		return OnesOwn / (SharedBetween >= 1.0f ? SharedBetween : ReserveSharedBetweenNow(Self, SkillTags));
	}
}

// ==========================================================================
// Strike -- Molten Cleave, Searing Hook, Pyroclasm
// ==========================================================================

void UCataclysmStrikeSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	// WHERE IT STARTS, before anything below asks where it is cast from: the player, or a minion of theirs (Gathering Dark,
	// 2026-12-21). NOT YET FOR A HELD SWING, which the player aims until it is let go: see `ReleaseTheSwing`.
	if (Params.ChargeTime <= 0.0f)
	{
		ChooseWhereItStarts();
	}

	// A ROW THAT PLACES A TRAP (W8, issue #2972, slice WS3) PLACES IT AND SWINGS NOTHING: the trap casts this row later.
	if (PlaceItsTrapInstead())
	{
		return;
	}

	// A GADGET'S AURA OF BURNING GROUND LAYS THE GROUND AND SWINGS AT NOBODY (Echo's, 2026-12-23), and the gadget is handed
	// the patch: it lays the next one in time and takes this one away when it falls. See `ACataclysmMinion::AsItsAura`.
	if (Params.bOnlyItsGround)
	{
		ACataclysmGroundZone* const Laid = LeaveGroundAt(CastOrigin());
		if (ACataclysmMinion* const Gadget = Cast<ACataclysmMinion>(FreeRepeatCastBy.Get()))
		{
			Gadget->TakeItsAurasGround(Laid);
		}
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	TimesStruckInTurn.Reset();

	// NO ENEMY HAS BEEN FOUND PINNED BY THIS USE YET, AND THE WEAPON TORN OUT OF NONE (Impale's skill enchantment,
	// DEM-SPR-H-4, 2026-12-21). See `StrikeTearsOutOfPinnedPercentStat`.
	FoundPinnedThisUse.Reset();
	TimesTornOut = 0;

	// A ROW THAT SPENDS EVERY FERVOUR HELD SPENDS IT NOW, ONCE THE USE IS PAID FOR. Issue #2885, the Death draft's N13,
	// slice DS4: the Wand's Requiem, "spend every Fervour you hold, the Ultimate's 50 among it". The cost was taken by
	// `ApplyCost` in the commit above; what is spent is that cost and every point left beside it, which the blow then
	// scales by (`ScalingSource=FervourSpent`). HERE, AT THE PRESS, as the cost is, and not when the blow lands, so a
	// wave whose swing waits on its animation spends what was held when it was pressed.
	//
	// A FREE START THAT PAYS NOTHING SPENDS NOTHING, a judgement of slice DS4: Follow Through's repeat "pays nothing"
	// (ruled 2026-09-24), so it empties no pool and its blow scales by nought. A free start that pays its cost (ruled
	// 2026-10-06) pays all.
	FervourSpentThisUse = 0.0f;
	if (Params.bSpendsAllFervour && (!bFreeRepeat || bFreeRepeatPaysCost))
	{
		UAbilitySystemComponent* Spender = GetAbilitySystemComponentFromActorInfo();
		const float Rest = UCataclysmFervour::SpendAll(Spender);
		// WHAT THE COMMIT TOOK AND NOT WHAT THE COST ASKS: a holder of Sanguine Ledger may have been short of it, and pays
		// what is missing with health, which is no Fervour spent.
		// AND WHAT COLLAPSING STAR SPENT OF THE SAME BAR (2026-12-22): "the bar is spent once" and both count it.
		FervourSpentThisUse = FervourPaidThisCommit + CollapseSpentThisUse + Rest;

		// AND THE REST IS PART OF WHAT THIS USE SPENT IN ALL, beside the cost `CommitAndBegin` counted: Pyre sizes the wave
		// by every Fervour it spent (the Death finish slice A, 2026-11-26).
		FervourSpentByThisUse += Rest;
		MarkTheUseAsSpendingFervour();

		// AND THE REST IS A SPEND, recorded as `ApplyCost` records the cost: the clock, `fervour_spent` with the
		// amount and this skill's tags, Cinders Kept's share, and the War classes' count of Fervour spent. The Death
		// skills merge, obligation 1 ("Requiem calls NoteFervourSpent"). TWO RECORDS FOR ONE PRESS, the cost's and the
		// rest's, a judgement: `ApplyCost` is every skill's and records before this runs, and a 50 cost is whole tens,
		// so "for every 10 Fervour spent" pays the same on the two as on their sum.
		if (UCataclysmAbilitySystemComponent* Paying = Cast<UCataclysmAbilitySystemComponent>(Spender);
			Paying && Rest > 0.0f)
		{
			Paying->NoteFervourSpent(Rest, &SkillTagsForStats());
			FCataclysmWarFervour::NoteFervourSpentOrDrained(Paying, Rest);
		}
	}

	// EVERYTHING BELOW WAITS FOR THE WEAPON TO ARRIVE. Issue #1133. Until this,
	// the whole of it ran in the frame the ability activated while the swing
	// animation played for a second or more beside it, so an enemy took damage
	// and the arc was drawn while the weapon was still going backwards.
	//
	// THE END OF THE ABILITY IS INSIDE HERE FOR THE SAME REASON. Ending it on
	// the line after this call would cancel the wait and no blow would land at
	// all. `WhenTheSwingConnects` says so; this is the shape its comment points
	// at.
	//
	// THE HANDLE AND THE ACTOR INFORMATION ARE ASKED FOR AGAIN RATHER THAN
	// CAPTURED. `ActorInfo` is a raw pointer owned by the ability system and
	// holding it across a wait is not safe. `Finish` below already takes this
	// route, and it is the same three accessors.
	//
	// ARMED HERE RATHER THAN WHEN THE SWORD GOES IN, because the key is already
	// down at this moment and has to be let go before the second press counts.
	// See `InputPressed`.
	bKeyReleasedSincePlanting = false;

	// A ROW WITH A `ChargeTime` DRAWS THE SWING BACK INSTEAD OF SWINGING, AND
	// DOES NOT WAIT FOR THE ANIMATION FIRST. Backswing: "draw the greatsword
	// back and hold." Two rows in the sheet state one and both are Greatsword
	// Demonic. Issue #1141.
	//
	// BEFORE `WhenTheSwingConnects` RATHER THAN INSIDE IT, and that ordering is
	// the point. Every other Strike waits for the moment its clip connects and
	// then hits; a hold has no such moment yet, because when the blow lands is
	// the player's decision. Putting the hold inside the wait would delay the
	// start of the wind-up by the length of an attack animation the player never
	// asked to play.
	//
	// **THE WIND-UP HAS NO ANIMATION OF ITS OWN AND THIS DOES NOT GIVE IT ONE.**
	// `CommitAndBegin` has already played whatever attack clip the character
	// cycles, so a held swing currently looks like an ordinary swing followed by
	// standing still. There is no draw-back clip in the project to play instead;
	// issue #1126 is that every weapon swings the same three unarmed clips.
	// A ROW THAT DRIVES THE STRIKE INTO THE GROUND AT THE AIM: Warlord's Decree's skill enchantment (WAR-GS-U-3, approved by
	// the coordinating session 2026-12-14). The point is taken now, at the press, and fixed there for the wind-up
	// (ruled). NOTHING IS DRAWN THERE: the owner, 2026-12-14, "They don't need a ground marker at all if you're talking
	// about the player abilities." A free start given its own origin keeps that origin, as `SwingApex` does for an aimed
	// enemy.
	bStrikesAtAFixedPoint = false;
	if (const float AtAimCm = CastAtAimCm(); AtAimCm > 0.0f && !bFreeRepeatHasOrigin)
	{
		FixedStrikePoint = AimedPointWithin(AtAimCm);
		bStrikesAtAFixedPoint = true;
	}
	// AND A GADGET'S CAST OF A SKILL THAT DRAGS WHAT IT STRIKES (Many Arms' skill enchantment, VOI-WHP-U-1, 2026-12-23): the
	// point is within the row's distance of the GADGET, toward the enemy it aims at. A trap's cast aims at the place it is
	// cast from, so its point is that place and nothing changes. A skill that drags nobody keeps its origin, as above.
	else if (AtAimCm > 0.0f && ForcedMovementNames(TEXT("Pull")) && FVector::Dist2D(AimPoint(), CastOrigin()) > 1.0f)
	{
		FixedStrikePoint = AimedPointWithin(AtAimCm);
		bStrikesAtAFixedPoint = true;
	}

	// A ROW THAT LEAVES THE SPIN AS A STORM WHERE IT IS CAST FIXES THAT POINT NOW, AT THE PRESS (Whirlwind of Steel's
	// skill enchantment, WAR-WHP-U-6, approved by the coordinating session 2026-12-19). A spin only, and not a free start
	// given its own origin, which keeps that origin. See `StrikeSpinLeftWhereCastStat`.
	bLeftAsAStormThisUse = false;
	bStormLetItsUserGo = false;
	if (Params.Duration > 0.0f && Params.Interval > 0.0f && !bFreeRepeatHasOrigin && SpinIsLeftWhereCast())
	{
		FixedStrikePoint = CastOrigin();
		bStrikesAtAFixedPoint = true;
		bLeftAsAStormThisUse = true;
	}

	// AND WHAT THE STRIKE COMES OUT OF THERE IS SEEN FOR THE WHOLE USE (Many Arms, VOI-WHP-U-1), as wide as it reaches.
	FCataclysmSkillVisuals::EndLasting(PointItStrikesFrom);
	if (const AActor* const Self = bStrikesAtAFixedPoint ? Avatar() : nullptr)
	{
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = FixedStrikePoint;
		Place.RadiusCm = SwingReachCm();
		Place.bFromADevice = CastingDevice() != nullptr;
		Place.bFromACopy = bFreeRepeatHasOrigin && !Place.bFromADevice;
		PointItStrikesFrom = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(),
																   ECataclysmVisualMoment::HoldsAPlace, Place);
	}

	// A ROW THAT RECALLS THE THROWN AXE DOES IT NOW, AT THE PRESS (Sundering Arc's skill enchantment, WAR-GAX-H-1, approved
	// by the coordinating session 2026-12-19): the axe's flight ends where it is, and this use's swing reaches as far as
	// the axe was from where the swing starts, capped by the row. Before the swing waits for its animation, so "at once" is
	// the press. NOT FOR A FREE REPEAT, which is not a use. See `StrikeRecallsTheThrownAxeMetresStat`.
	bAxeRecalledThisUse = false;
	RecalledAxeReachCm = 0.0f;
	if (const float RecallCapCm = bFreeRepeat ? 0.0f : RecallsTheThrownAxeCm(); RecallCapCm > 0.0f)
	{
		AActor* Holder = Avatar();
		if (UCataclysmProjectileSkill* Thrower = Holder ? ThrownAxeInFlight() : nullptr)
		{
			ACataclysmProjectile* Axe = Thrower->InFlight;
			const float AxeCm = static_cast<float>(FVector::Dist2D(Axe->GetActorLocation(), CastOrigin()));
			RecalledAxeReachCm = FMath::Min(AxeCm, RecallCapCm);
			bAxeRecalledThisUse = true;
			Axe->EndRecalledToTheHand();
			UE_LOG(LogCataclysm, Log, TEXT("'%s' recalled '%s' from %.0fcm; its swing reaches %.0fcm."), *SkillName,
				   *Thrower->SkillName, AxeCm, SwingReachCm());
		}
	}

	// A ROW THAT CARRIES THE USER TO THE ENEMY THAT LAST HIT THEM DOES IT NOW, AT THE PRESS, so the swing is made beside it
	// (Searing Hook's skill enchantment, DEM-FST-H-1, 2026-12-21). See `StrikeCarriesYouToLastStrikerMetresStat`.
	GoToTheLastStriker();

	// AND FREEFALL, for a use that has gone to nobody yet and that no enemy is in reach of. The Singularity's tree, 2026-12-22.
	GoToTheNearestEnemy();

	if (Params.ChargeTime > 0.0f)
	{
		BeginTheHold();
		return;
	}

	ShowTheStrikeToCome();
	WhenTheSwingConnects([this]()
	{
		// WHAT SHOWED WHERE THIS BLOW FALLS IS OVER AS IT DOES.
		FCataclysmSkillVisuals::EndLasting(StrikeToCome);

		// A ROW THAT LEAVES ITS WEAPON IN THE GROUND NEVER SWINGS. The
		// Greatsword's Buried Fire: "drive the greatsword into the ground and
		// leave it there." Everything below this assumes a blow that lands now
		// -- a cone of targets, an arc drawn, an ability that ends -- and a
		// plant is none of those things.
		if (Params.bDisarmsUntilRecalled)
		{
			if (!PlantTheWeapon())
			{
				EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
						   GetCurrentActivationInfo(), true, true);
			}

			// DELIBERATELY NOT ENDED WHEN THE PLANT SUCCEEDED. The skill stays
			// active for as long as the sword stands, so that the second press
			// reaches `InputPressed` rather than the Special slot's cooldown.
			//
			// BUT THE ACT IS OVER: the sword is in the ground and the player is not swinging. The skill-use slow, the
			// owner's ruling of 2026-12-06, ends with the swing's time.
			NoteTheActIsOver();
			return;
		}

		// WHO HOLDS THIS SKILL, AND UNDER WHICH HANDLE, ASKED BEFORE THE BLOW, so the question below asks nothing of
		// this skill's own state. Issue #3215.
		const FGameplayAbilityActorInfo* const HeldBy = GetCurrentActorInfo();
		const TWeakObjectPtr<UAbilitySystemComponent> Holder = HeldBy ? HeldBy->AbilitySystemComponent.Get() : nullptr;
		const FGameplayAbilitySpecHandle Held = GetCurrentAbilitySpecHandle();

		SwingsMade = 0;
		// WHERE A SWING THAT A ROW THROWS, ROLLS OUT OR HAULS WITH IS CENTRED, for `StrikeAgainLater`: such a swing answers
		// before `SwingOnce` writes its own apex.
		LastSwingApex = bStrikesAtAFixedPoint ? FixedStrikePoint : CastOrigin();
		bLastSwingReachedTheBodyEdge = false;
		// AND THIS USE'S RECORD OF WHAT ITS SPIN STRUCK STARTS EMPTY (WAR-GAX-U-5). An ability is instanced per actor.
		StruckThisSpin.Reset();
		FinalHitReachedBeyondItsReach = 0;
		// AND THE DEATHS THAT LENGTHEN IT ARE HEARD FROM ITS FIRST SWING ON (Many Arms, 2026-12-23).
		LashesAddedByDeaths = 0;
		if (RepeatsInTheSpin() > 0 && FromWornRows(StrikeLashesAddedByDeathsStat) > 0.0f)
		{
			if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
			{
				Events->OnDeath.Remove(SpinDeathHandle);
				SpinDeathHandle = Events->OnDeath.AddUObject(this, &UCataclysmStrikeSkill::OnSomeoneDiedDuringTheSpin);
			}
		}

		// A ROW THAT OPENS BOWLS IN A LINE SWINGS NOTHING AT THE FEET AND LEAVES NO PIT THERE: the bowls are the blow
		// (Break the World's skill enchantment, DEM-HAM-U-4, 2026-12-19). `OpenTheNextBowl` ends the use after the last.
		if (const int32 Bowls = BowlsInALineWithRows(); Bowls > 0)
		{
			BeginTheBowls(Bowls);
			return;
		}

		SwingOnce();

		// A SKILL TAKEN BACK BY ITS OWN BLOW STOPS HERE. Issue #3215: in the owner's game of 2026-12-08 this blow killed
		// the corrupted double, the double's death changed the worn gear, and the gear change took every slot skill back
		// and granted it again, this one included, inside `SwingOnce`. What is below asks this skill for its actor and
		// its handle, which crashed the game. The gear change no longer takes back an unchanged skill; this is the
		// second line. ONLY A SKILL WHOSE GRANT IS GONE, not one merely ended: a skill a retaliation cancelled inside
		// its own first swing still leaves its ground, as before (the spin check below).
		if (!Holder.IsExplicitlyNull() && (!Holder.IsValid() || !Holder->FindAbilitySpecFromHandle(Held)))
		{
			return;
		}

		// AND THE SAME BLOW LANDS AGAIN LATER IN THE SAME PLACE, for a row stating `StrikesAgainAfter`.
		StrikeAgainLater();

		AActor* Self = Avatar();
		if (Self)
		{
			// Under the caster's own feet: Pyroclasm leaves "the ground within 5 meters". MOLTEN CLEAVE'S LIES ACROSS
			// ITS ARC (`GroundAcrossArc=1`, 2026-12-18), and a row may throw it forward instead (DEM-GAX-H-1). See
			// `LeaveStrikeGround`.
			//
			// "THE CASTER'S FEET" ARE WHERE THE USE IS CAST FROM, here and for the
			// zone and the terrain below: a gadget's copy leaves them at the
			// gadget. Ruled 2026-10-14; see `CastOrigin`.
			ACataclysmGroundZone* const CentreGround = LeaveStrikeGround(
				CastOrigin(), StartsElsewhere() ? AimDirection() : Self->GetActorForwardVector());

			// AND THE FISSURES A ROW OPENS FROM THAT GROUND IN A STAR, the first along the facing the ridge below takes:
			// the swing's own, or the aim for a use cast from another place. Earthquake's star (WAR-HAM-H-1), accepted
			// 2026-12-10. Nothing for a character with no row, and nothing for a Strike that leaves no ground.
			LeaveGroundStarAt(CastOrigin(), StartsElsewhere() ? AimDirection() : Self->GetActorForwardVector(),
							  CentreGround);

			// AND THE ZONE A ROW GIVES A STRIKE THAT STATES NO GROUND, in the same place: "your spells leave a
			// persistent AOE zone at the impact point". Ruled 2026-10-06. Nothing for a character with no row.
			LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, CastOrigin());

			// AND THE TERRAIN, WHICH IS A DIFFERENT THING FROM THE GROUND ABOVE.
			// Three Strike rows leave some: the Spear's Thicket raises spears
			// within 12 metres, the Warhammer's Break the World collapses the
			// floor within 12, and its Upthrust drives a ridge along a 10 metre
			// line.
			//
			// THE TWO ENDS DIFFER FOR A WALL AND ONLY FOR A WALL. A pit and a
			// thicket are circles centred on the caster, so both ends are its
			// feet. A ridge runs away from the caster along the way it is facing,
			// for the length its row states -- which is what "along a 10 meter
			// line" means, and is the only reading under which `TerrainSize` is a
			// length rather than a radius.
			//
			// THE SWING'S OWN FACING, taken at the moment the weapon connects
			// rather than when the ability began, so a player who turned during
			// the wind-up raises the ridge where they are pointing now.
			//
			// A USE CAST FROM ANOTHER PLACE RUNS ITS RIDGE ALONG ITS AIM, because
			// it turned nobody to face it. Ruled 2026-10-14.
			const FVector Feet = CastOrigin();
			const FVector Ahead = StartsElsewhere() ? AimDirection() : Self->GetActorForwardVector();
			const bool bIsWall = ACataclysmTerrain::KindFromCell(Params.Terrain)
				== ECataclysmTerrainKind::Wall;
			// UNLESS A ROW LAYS THE ROUND TERRAIN AS A LINE THE WAY THE CASTER FACES: Thicket's skill enchantment,
			// DEM-SPR-U-5, 2026-12-18. The near end is at the feet, so the line's rounded near end reaches its own
			// half-width behind them, and the far end is placed so the line is the row's length from end to end, as a
			// Groundbreaker crack is. `ThicketLineHalfWidthCm` either side, passed as a share of the row's radius.
			const float ThicketCm = bIsWall || Params.TerrainSizeCm <= 0.0f ? 0.0f : ThicketLineCm();
			if (ThicketCm > 0.0f)
			{
				const float WidthShare = ThicketLineHalfWidthCm / Params.TerrainSizeCm;
				const float HalfWidthCm = Params.TerrainSizeCm * AreaOfEffectMultiplier() * WidthShare;
				const float LineCm = FMath::Max(0.0f, ThicketCm - 2.0f * HalfWidthCm);
				FVector Way = Ahead;
				Way.Z = 0.0f;
				LeaveTerrainAlong(Feet, Feet + Way.GetSafeNormal() * LineCm, WidthShare);
			}
			else
			{
				// A RIDGE IS AS LONG AS ITS BLOW REACHES WITH MORE AREA, as its ring is: what carries an area tag grows. The
				// coordinating session's ruling of 2026-12-23; until then it stayed at the row's 10 metres.
				const float RidgeCm = Params.TerrainSizeCm
					* (SkillTags.HasTag(UCataclysmDamageCalculation::AreaDamageTag()) ? AreaOfEffectMultiplier() : 1.0f);
				LeaveTerrainAlong(Feet, bIsWall ? Feet + Ahead * RidgeCm : Feet);
			}
		}

		// A RING A ROW ROLLS OUT IS NOT OVER UNTIL IT IS OUT (Requiem's skill enchantment, DTH-WND-U-2, 2026-12-14):
		// `TravelTheRing` ends the use when the ring has travelled its distance.
		if (bRingTravelling)
		{
			return;
		}

		// NOR ARE HAULS STILL TO COME (Last Toll's skill enchantment, DTH-WHP-U-4, 2026-12-19): `HaulTheNext` ends the use
		// after the last enemy's turn.
		if (bHauling)
		{
			return;
		}

		// NOR IS A SWING WHOSE WAVE A ROW SENDS ON (Grim Swath's skill enchantment, DTH-GAX-H-3, 2026-12-14):
		// `TravelTheWave` ends the use when the wave has travelled its distance.
		if (bWaveTravelling)
		{
			return;
		}

		// A single swing with no duration is over. Pyroclasm's spin is the
		// other case: it repeats for Duration and then lands its final hit.
		const bool bRepeats = Params.Duration > 0.0f && Params.Interval > 0.0f;
		UWorld* World = Self ? Self->GetWorld() : nullptr;
		if (!bRepeats || !World)
		{
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
					   GetCurrentActivationInfo(), true, false);
			return;
		}

		// A SPIN ENDED BY ITS OWN FIRST SWING DOES NOT GO ON SPINNING. Ruled
		// 2026-10-08. `SwingOnce` above lands blows, and a blow can come back
		// on the caster before it returns -- a retaliation, a reflected share --
		// which under `hit_taken_cancels_skills` cancels this skill there and
		// then: the engine ends an ability at once, even from inside its own
		// call. Whatever ends a skill clears the timers it HOLDS, and these two
		// are not set yet, so setting them now would start a spin on a skill
		// that is over: nothing would clear them, and it would swing for its
		// whole length and land its final hit.
		//
		// WHAT THIS CALL HAD ALREADY DONE STAYS DONE: the first swing, the
		// ground and the terrain above. Only what was still to come is lost.
		const bool bEndedByItsOwnFirstSwing = !IsActive();
		if (bEndedByItsOwnFirstSwing)
		{
			return;
		}

		// MORE SWINGS IN THE SAME LENGTH WITH MORE ATTACK SPEED: the stated interval divided by how much faster than its
		// weapon the character swings this skill, read once here (attack speed's intervals, ruled 2026-12-13 and
		// 2026-12-14). `Duration`, and so `FinishTimer` below, does not move.
		SpinInterval = UCataclysmBasicAttack::ScaledInterval(
			Params.Interval,
			UCataclysmBasicAttack::AttackSpeedRatioFor(
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()), SkillTagsForStats(),
				Self));
		// AND TWICE AS MANY FOR A USE MADE TWICE (2026-12-23).
		SpinInterval = IntervalWhenMadeTwice(SpinInterval, Params.Duration, /*bOneAtOnce=*/true);
		SpinRepeatsMade = 0;
		World->GetTimerManager().SetTimer(
			RepeatTimer, this, &UCataclysmStrikeSkill::Repeat,
			SpinInterval, /*bLoop=*/true, /*InFirstDelay=*/SpinInterval);
		World->GetTimerManager().SetTimer(
			FinishTimer, this, &UCataclysmStrikeSkill::Finish,
			Params.Duration + LashesAddedByDeaths * SpinInterval, /*bLoop=*/false);

		// AND A SPIN LEFT AS A STORM LETS ITS USER GO NOW, ITS FIRST SWING LANDED (WAR-WHP-U-6): the rest of the spin
		// strikes from where it was cast while the user acts freely. See `StrikeSpinLeftWhereCastStat`.
		if (bLeftAsAStormThisUse)
		{
			LetTheStormsUserGo();
		}
	});
}

const TCHAR* UCataclysmStrikeSkill::LaterBlowWhereYouStandStat = TEXT("later_blow_where_you_stand");
const TCHAR* UCataclysmStrikeSkill::LaterBlowDragsWithinMetresStat = TEXT("later_blow_drags_within_metres");
const TCHAR* UCataclysmStrikeSkill::LaterBlowDragsMetresStat = TEXT("later_blow_drags_metres");

void UCataclysmStrikeSkill::StrikeAgainLater()
{
	if (Params.StrikesAgainAfterSeconds <= 0.0f)
	{
		return;
	}

	// THE ROW AS THIS SKILL WAS STAMPED, as a trap's cast takes it, and it strikes once: no third blow.
	FCataclysmWeaponSkill Again = RowForItsTrap();
	Again.Params.StrikesAgainAfterSeconds = 0.0f;

	FCataclysmUseFigures Figures = FiguresOfThisUse();
	Figures.bReachesToTheBodyEdge = bLastSwingReachedTheBodyEdge;
	FCataclysmLaterBlow How;
	How.bWhereTheUserStands = FromWornRows(LaterBlowWhereYouStandStat) > 0.0f;
	How.DragsWithinCm = AreaFromWornRowsCm(LaterBlowDragsWithinMetresStat);
	How.DragsCm = FromWornRows(LaterBlowDragsMetresStat) * 100.0f;
	StrikeOnceMoreLater(Again, Figures, LastSwingApex,
						LastSwingApex + AimDirection() * FMath::Max(SwingReachCm(), 100.0f), Params.StrikesAgainAfterSeconds, How);
}

void UCataclysmStrikeSkill::StrikeASecondTime(float BlowPercent)
{
	const float RowPercent = GetDamagePercent();
	if (MadeTwiceShare <= 0.0f || BlowPercent <= 0.0f || RowPercent <= 0.0f)
	{
		return;
	}
	FCataclysmWeaponSkill Again = RowForItsTrap();
	FCataclysmSkillShapeParams& Its = Again.Params;
	Its.ChargeTime = 0.0f;
	Its.ChargeBreaksOn.Reset();
	Its.HoldForbids.Reset();
	Its.Duration = 0.0f;
	Its.Interval = 0.0f;
	Its.FinalHitPercent = 0.0f;
	Its.GroundRadiusCm = 0.0f;
	Its.GroundDuration = 0.0f;
	// THE FIRST BLOW'S OWN FIGURE, what the hold and the hits taken made of it included, as a multiplier on the row's.
	Its.ScalingSource.Reset();
	Its.MoreDamagePer = 0.0f;
	Its.MinDamagePercent = 0.0f;
	Its.MaxDamagePercent = 0.0f;
	FCataclysmUseFigures Figures = FiguresOfThisUse();
	Figures.MoreMultiplier *= MadeTwiceShare * BlowPercent / RowPercent;
	Figures.bReachesToTheBodyEdge = bLastSwingReachedTheBodyEdge;
	StrikeOnceMoreLater(Again, Figures, LastSwingApex,
						LastSwingApex + AimDirection() * FMath::Max(SwingReachCm(), 100.0f), SecondsToASecondBlow);
}

int32 UCataclysmStrikeSkill::RepeatsInTheSpin() const
{
	if (Params.Duration <= 0.0f || Params.Interval <= 0.0f)
	{
		return 0;
	}
	// THIS SPIN'S INTERVAL ONCE IT HAS STARTED, the stated one before: the two are equal for a character swinging at its
	// weapon's own rate.
	const float Interval = SpinInterval > 0.0f ? SpinInterval : Params.Interval;
	// A HAIR ADDED BEFORE ROUNDING DOWN, so a quotient that float division leaves a little under a whole number still
	// counts the swing due at the end. 3 / 0.5 is exact; the hair is for rows with less tidy figures.
	// AND THE LASHES DEATHS HAVE ADDED TO THIS USE (Many Arms, 2026-12-23), nought for every other strike.
	return FMath::FloorToInt(Params.Duration / Interval + 1.0e-3f) + LashesAddedByDeaths;
}

const TCHAR* UCataclysmStrikeSkill::MeleeArcFullCircleStat = TEXT("melee_arc_full_circle");

const TCHAR* UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat = TEXT("strike_arc_at_least_degrees");

float UCataclysmStrikeSkill::ArcAtLeastDegrees() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, which carry its slot: a weapon skill's
	// row states `Slot.Heavy` among its tags and `UCataclysmWeaponSkills::StampOnto`
	// copies them here. So a row requiring `Slot.Heavy` reaches the heavy attack
	// and no other skill.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Clamp(Mine->StatForSkill(FName(StrikeArcAtLeastDegreesStat), SkillTags, 0.0f), 0.0f, 360.0f)
		: 0.0f;
}

bool UCataclysmStrikeSkill::RowsMakeItAFullCircle(const UCataclysmAbilitySystemComponent* Holder,
												  const FGameplayTagContainer& Tags, int32 MaxTargets)
{
	if (!Holder)
	{
		return false;
	}
	// `StrikeArcAtLeastDegreesStat` LIFTS THE LIMIT ON HOW MANY ARE STRUCK (`SwingOnce`), and `MeleeArcFullCircleStat` does
	// not: a full circle that strikes one enemy only says from where that one is picked.
	if (Holder->StatForSkill(FName(StrikeArcAtLeastDegreesStat), Tags, 0.0f) >= 360.0f)
	{
		return true;
	}
	static const FGameplayTag Melee = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
	return MaxTargets <= 0 && Melee.IsValid() && Tags.HasTag(Melee)
		&& Holder->StatForSkill(FName(MeleeArcFullCircleStat), Tags, 0.0f) > 0.0f;
}

bool UCataclysmStrikeSkill::RadiusIsAnAreaWithoutItsTag() const
{
	return RowsMakeItAFullCircle(Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()), SkillTags,
								 Params.MaxTargets);
}

float UCataclysmStrikeSkill::ArcDegrees() const
{
	// NEVER NARROWER THAN A ROW SAYS THIS STRIKE IS. Ruled 2026-10-07. The
	// larger of the two, so a strike already wider than the row is not narrowed.
	// FOR A STRIKE OF ANY KIND, a judgement by the writing session: the sentence
	// says "your heavy attack" and does not say melee.
	const float Stated = FMath::Max(Params.AngleDegrees, ArcAtLeastDegrees());

	// A SPELL'S CONE IS NEVER WIDENED BY EVERY SWING LANDS. The sentence says
	// "your melee arc", and a strike carries `Type.Melee` exactly when it is
	// made with a melee weapon, which the generator has enforced since issue
	// #944.
	static const FGameplayTag Melee = FGameplayTag::RequestGameplayTag(
		FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
	if (!Melee.IsValid() || !SkillTags.HasTag(Melee))
	{
		return Stated;
	}

	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (Mine && Mine->StatForSkill(FName(MeleeArcFullCircleStat), SkillTags, 0.0f) > 0.0f)
	{
		return 360.0f;
	}
	return Stated;
}

float UCataclysmStrikeSkill::WidenedToDegrees(float SweptDegrees) const
{
	// A ROW THAT STATES 150 AND IS WIDENED TO 180 LOOKS THE SAME, so it takes 30 degrees more to be drawn as another strike.
	const float Degrees = ThisUseHitsAllWithinCm > 0.0f ? 360.0f : SweptDegrees;
	return Degrees >= 170.0f && Degrees > Params.AngleDegrees + 30.0f ? Degrees : 0.0f;
}

ECataclysmMovementPart UCataclysmStrikeSkill::BeginsWithMovement() const
{
	const float Degrees = WidenedToDegrees(ArcDegrees());
	const ECataclysmMovementPart Part = Degrees >= 270.0f ? ECataclysmMovementPart::Round : ECataclysmMovementPart::Wide;
	return Degrees > 0.0f && FCataclysmSkillMovements::Find(LooksAs(), Part, 0) ? Part : ECataclysmMovementPart::Start;
}

const TCHAR* UCataclysmStrikeSkill::StrikeLineMetresStat = TEXT("strike_line_metres");
const TCHAR* UCataclysmStrikeSkill::PlantedWeaponRecallStrikesTheLineStat =
	TEXT("planted_weapon_recall_strikes_the_line");

bool UCataclysmStrikeSkill::RecallStrikesTheLineWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Buried Fire and no other planted weapon.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(PlantedWeaponRecallStrikesTheLineStat), SkillTags, 0.0f) > 0.0f;
}
const TCHAR* UCataclysmStrikeSkill::StrikeRearMetresStat = TEXT("strike_rear_metres");
const TCHAR* UCataclysmStrikeSkill::StrikeRearDamagePercentStat = TEXT("strike_rear_damage_percent");

float UCataclysmStrikeSkill::RearReachCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `LineReachCm` is, so the row reaches Reaping Arc and no other skill.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const float Metres = Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeRearMetresStat), SkillTags, 0.0f)) : 0.0f;
	return FCataclysmRowAreas::GrownCm(FName(StrikeRearMetresStat), Metres * 100.0f, *this);
}

float UCataclysmStrikeSkill::RearDamagePercent() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeRearDamagePercentStat), SkillTags, 0.0f)) : 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::StrikeCracksBackPercentStat = TEXT("strike_cracks_back_percent");

float UCataclysmStrikeSkill::CracksBackPercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Searing Lash and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeCracksBackPercentStat), SkillTags, 0.0f)) : 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::StrikeTearsOutOfPinnedPercentStat = TEXT("strike_tears_out_of_pinned_percent");

float UCataclysmStrikeSkill::TearsOutOfPinnedPercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Impale and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeTearsOutOfPinnedPercentStat), SkillTags, 0.0f))
				: 0.0f;
}

bool UCataclysmStrikeSkill::LeavesThePinOff(const AActor* Target) const
{
	return Target && FoundPinnedThisUse.Contains(Target);
}

void UCataclysmStrikeSkill::TearTheWeaponOutOf(AActor* Pinned, const FVector& StoodAt, float Percent)
{
	// ONLY FOR A BLOW THAT LANDED: an evaded blow applies nothing it carries (the owner, 2026-09-05), and leaves the pin.
	AActor* Self = Avatar();
	if (!Self || Percent <= 0.0f || !BlowLandedOn(Pinned))
	{
		return;
	}

	// ROUND WHERE IT STANDS NOW, which is where it stood unless the blow moved it, and where it stood for one the blow killed
	// and removed. AN AREA HIT OF THIS SKILL, carrying what the use spent from next-use charges as the blow did, through
	// `ApplyHit` and not `HitTargets`, so it lays nothing the row states: through `HitTargets` it would pin again.
	const FVector At = IsValid(Pinned) ? Pinned->GetActorLocation() : StoodAt;
	FCataclysmHitDelivery Tear = FCataclysmHitDelivery::Area();
	Tear.CritChancePercent = CritChancePercent;
	Tear.Skill = this;
	Tear.UseNumber = UseNumber; // D1-1: this use's blow.
	Tear.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	Tear.DamageMultiplierSpent = LastNextUseMoreMultiplier;
	int32 Struck = 0;
	for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, At,
																 TearsOutWithinCm * AreaOfEffectMultiplier()))
	{
		if (UCataclysmSkillEffects::ApplyHit(Self, Near, Percent, SkillTags, Tear) > 0.0f)
		{
			++Struck;
		}
	}
	++TimesTornOut;
	if (DrawsItsOwnEffects())
	{
		FCataclysmVisualPlace Torn;
		Torn.At = Torn.Toward = At;
		Torn.RadiusCm = TearsOutWithinCm * AreaOfEffectMultiplier();
		FCataclysmSkillVisuals::Play(Self, LooksAs(), ECataclysmVisualMoment::Rupture, TypeItsEffectsAreDrawnAs(), Torn);
	}

	// AND THE PIN ENDS, AFTER THE DAMAGE, so the enemy torn from took it with whatever its pin adds. THE WHOLE PIN: the
	// effect goes, whoever laid it, with any increase it carried (`ReleasePin`).
	if (IsValid(Pinned))
	{
		UCataclysmSkillEffects::ReleasePin(Pinned);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' was torn out of %s, striking %d for %.0f%% weapon damage."), *SkillName,
		   *GetNameSafe(Pinned), Struck, Percent);
}

const TCHAR* UCataclysmStrikeSkill::StrikeOntoOneArmouredPercentPerOtherStat =
	TEXT("strike_onto_one_armoured_percent_per_other");

float UCataclysmStrikeSkill::OntoOneArmouredPercentPerOther() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Sundering Arc and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeOntoOneArmouredPercentPerOtherStat), SkillTags, 0.0f))
		: 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::StrikeMoreToTheDownedPercentStat = TEXT("strike_more_to_the_downed_percent");
const TCHAR* UCataclysmStrikeSkill::StrikeKeepsDownLongerSecondsStat = TEXT("strike_keeps_down_longer_seconds");

float UCataclysmStrikeSkill::MoreToTheDownedPercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Molten Crush and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeMoreToTheDownedPercentStat), SkillTags, 0.0f))
				: 0.0f;
}

float UCataclysmStrikeSkill::KeepsDownLongerSeconds() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as the one above. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeKeepsDownLongerSecondsStat), SkillTags, 0.0f))
				: 0.0f;
}

bool UCataclysmStrikeSkill::LeavesTheKnockbackOff(const AActor* Target) const
{
	return Target && FoundDownThisSwing.Contains(Target);
}

float UCataclysmStrikeSkill::MoreDamageMultiplierAgainst(const AActor* Target) const
{
	float Multiplier = 1.0f;
	if (Target && StruckAlone.Get() == Target)
	{
		Multiplier *= 1.0f + MoreToTheOneStruckAlonePercent / 100.0f;
	}
	if (Target && FoundDownThisSwing.Contains(Target))
	{
		Multiplier *= 1.0f + MoreToTheDownedPercent() / 100.0f;
	}
	return Multiplier;
}

const TCHAR* UCataclysmStrikeSkill::StrikeWoundBurstsPercentStat = TEXT("strike_wound_bursts_percent");
const TCHAR* UCataclysmStrikeSkill::StrikeWoundBurstMetresStat = TEXT("strike_wound_burst_metres");

float UCataclysmStrikeSkill::WoundBurstsPercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Emberpierce and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeWoundBurstsPercentStat), SkillTags, 0.0f)) : 0.0f;
}

float UCataclysmStrikeSkill::WoundBurstMetres() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as the one above. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeWoundBurstMetresStat), SkillTags, 0.0f)) : 0.0f;
}

namespace CataclysmStrikeWound
{
	/** How often a wound looks where the enemy carrying it stands, so it can burst where one stood whose body has gone. */
	constexpr float LookSeconds = 0.1f;

	/**
	 * One wound a stab left, until it bursts. EVERY FIGURE BY VALUE: the use that left it has ended, its skill may be on its
	 * next use, and a gadget's or a free start's skill object has gone.
	 */
	struct FWound
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AActor> Caster;
		TWeakObjectPtr<AActor> Wounded;
		FVector Place = FVector::ZeroVector;
		float Percent = 0.0f;
		float RadiusCm = 0.0f;
		FGameplayTagContainer Tags;
		FCataclysmHitDelivery Delivery;
		bool bBurns = false;
		FName DamageType;
		/** What the skill's own effects are drawn as, when it has any (`FCataclysmSkillVisuals`). */
		FName LooksAs;
		FName DrawnAsType;
		FString SkillName;
		int32 Floor = 0;
		int32 LooksLeft = 0;
		FTimerHandle Timer;
	};

	/** Which floor the run is on, or nought where there is no dungeon, as in a test's world. */
	int32 FloorNumberIn(UWorld* World)
	{
		const ACataclysmDungeonGameMode* Dungeon = ACataclysmDungeonGameMode::InWorld(World);
		return Dungeon ? Dungeon->RunFloorNumber() : 0;
	}

	/** The burst. Nothing once its user is dead or on another floor: every floor is built at the same place. */
	void Burst(FWound& Wound)
	{
		AActor* const Caster = Wound.Caster.Get();
		UWorld* const World = Wound.World.Get();
		if (!Caster || !World || UCataclysmSkillEffects::IsDead(Caster) || FloorNumberIn(World) != Wound.Floor)
		{
			return;
		}
		// THE TAGS IN PLACE OF A SKILL OBJECT THAT HAS GONE, as a projectile's blow carries them.
		const UGameplayAbility* const Skill = Wound.Delivery.Skill.Get();
		Wound.Delivery.SkillTagsWithNoSkill = Skill ? nullptr : &Wound.Tags;
		int32 Struck = 0;
		for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(World, Caster, Wound.Place, Wound.RadiusCm))
		{
			FCataclysmDamageResult Resolved;
			const float Dealt = UCataclysmSkillEffects::ApplyHit(Caster, Near, Wound.Percent, Wound.Tags, Wound.Delivery,
																 &Resolved);
			if (Dealt <= 0.0f || Resolved.bEvaded)
			{
				continue;
			}
			++Struck;
			// ALIGHT, AS THE STAB SETS WHAT IT STRIKES.
			if (Wound.bBurns && CataclysmChanceRolls::HitMayInflictAilments(Caster, Resolved.bWasCritical))
			{
				UCataclysmSkillEffects::ApplyBurn(Caster, Near, Dealt,
												  /*bScalesWithInstigator=*/true,
												  /*bBurnIsDesigned=*/true,
												  /*DealtBy=*/nullptr, Skill,
												  Wound.Delivery.SkillTagsWithNoSkill,
												  Wound.Delivery.SkillRowWithNoSkill);
			}
		}
		if (FCataclysmSkillVisuals::HasOwn(Wound.LooksAs))
		{
			FCataclysmVisualPlace Place;
			Place.At = Wound.Place;
			Place.Toward = Wound.Place;
			Place.RadiusCm = Wound.RadiusCm;
			FCataclysmSkillVisuals::Play(Caster, Wound.LooksAs, ECataclysmVisualMoment::Rupture, Wound.DrawnAsType, Place);
		}
		else
		{
			UCataclysmStrikeEffect::PlayAt(Caster, Wound.Place, FVector::ForwardVector, Wound.DamageType, Wound.RadiusCm);
		}
		UE_LOG(LogCataclysm, Verbose, TEXT("A wound '%s' left burst, striking %d for %.0f%% weapon damage within %.0fcm."),
			   *Wound.SkillName, Struck, Wound.Percent, Wound.RadiusCm);
	}

	/** One look: keep where a living enemy stands; at the last look, burst. HANDED THE WOUND ITSELF, since clearing the
	 *  timer ends the function object that held it. */
	void Look(const TSharedRef<FWound> Wound)
	{
		const AActor* const Wounded = Wound->Wounded.Get();
		if (Wounded && !UCataclysmSkillEffects::IsDead(Wounded))
		{
			Wound->Place = Wounded->GetActorLocation();
		}
		if (--Wound->LooksLeft > 0)
		{
			return;
		}
		if (UWorld* const World = Wound->World.Get())
		{
			World->GetTimerManager().ClearTimer(Wound->Timer);
		}
		Burst(*Wound);
	}
}

void UCataclysmStrikeSkill::LeaveAWoundIn(AActor* Wounded, float PercentThisBlow, const FCataclysmHitDelivery& Delivery) const
{
	const float Share = WoundBurstsPercent();
	const float RadiusCm = WoundBurstMetres() * 100.0f * AreaOfEffectMultiplier();
	AActor* const Self = Avatar();
	UAbilitySystemComponent* const Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* const World = GetWorld();
	// ONE THE STAB KILLED IS WOUNDED TOO, even when its body has already gone: the wound bursts where it stood.
	if (Share <= 0.0f || RadiusCm <= 0.0f || !Self || !Mine || !World || !Wounded)
	{
		return;
	}

	const TSharedRef<CataclysmStrikeWound::FWound> Wound = MakeShared<CataclysmStrikeWound::FWound>();
	Wound->World = World;
	Wound->Caster = Self;
	Wound->Wounded = Wounded;
	Wound->Place = Wounded->GetActorLocation();
	Wound->Percent = PercentThisBlow * Share / 100.0f;
	Wound->RadiusCm = RadiusCm;
	Wound->Tags = SkillTags;
	// THE STAB'S OWN FIGURES, so the burst is priced as the stab was; an area hit; and who cast it and by which row, which a
	// skill object that has gone can no longer say.
	Wound->Delivery = Delivery;
	Wound->Delivery.bIsArea = true;
	Wound->Delivery.CastBy = FreeRepeatCastBy;
	Wound->Delivery.SkillRowWithNoSkill = UCataclysmSkillLevels::RowThatLevels(this);
	Wound->bBurns = Params.bBurns;
	Wound->DamageType = UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag());
	Wound->LooksAs = LooksAs();
	Wound->DrawnAsType = TypeItsEffectsAreDrawnAs();
	Wound->SkillName = SkillName;
	Wound->Floor = CataclysmStrikeWound::FloorNumberIn(World);
	Wound->LooksLeft = FMath::RoundToInt(WoundBurstsAfterSeconds / CataclysmStrikeWound::LookSeconds);

	// HELD BY THE ABILITY SYSTEM AND NOT BY THIS SKILL, as `StrikeAgainLater` holds its blow: the engine clears every timer an
	// ability holds as the ability ends, and this use ends with its swing.
	World->GetTimerManager().SetTimer(
		Wound->Timer, FTimerDelegate::CreateWeakLambda(Mine, [Wound]() { CataclysmStrikeWound::Look(Wound); }),
		CataclysmStrikeWound::LookSeconds, /*bLoop=*/true);

	// AND IT SHOWS UNTIL THEN, on the enemy while that lives, and where it lay when the stab has killed it.
	DrawItsOwnEffects(ECataclysmVisualMoment::Fester, Wound->Place, Wound->Place,
					  UCataclysmSkillEffects::IsDead(Wounded) ? nullptr : Wounded);
}

const TCHAR* UCataclysmStrikeSkill::StrikeMovesNecrosisMetresStat = TEXT("strike_moves_necrosis_metres");

float UCataclysmStrikeSkill::MovesNecrosisWithinCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Soul Lash and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeMovesNecrosisMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

void UCataclysmStrikeSkill::TearTheNecrosisOutOf(AActor* Struck, bool bCritical)
{
	AActor* const Self = Avatar();
	if (!Self || !Struck || CarriesNecrosisToTear.Get() != Struck)
	{
		return;
	}
	CarriesNecrosisToTear.Reset();
	const FCataclysmAilmentKind* const Necrosis = UCataclysmAilments::KindNamedInASkillRow(TEXT("Necrosis"));
	if (!Necrosis || !CataclysmChanceRolls::HitMayInflictAilments(Self, bCritical))
	{
		return;
	}

	// LAID FIRST AND TORN OUT AFTER, so a Necrosis nobody else can be given is not lost: the nearest that takes it, and with
	// none the first enemy keeps its own. Nearest first, as the search returns them.
	const float Magnitude = MovedNecrosisTimes * FMath::Max(0.0f, Params.AilmentMagnitude);
	for (AActor* Other :
		 UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, CarriedNecrosisAt, MovesNecrosisWithinCm()))
	{
		if (Other != Struck && !AtNoHealth(Other) && UCataclysmAilments::Apply(Self, Other, *Necrosis, Magnitude, this))
		{
			if (IsValid(Struck) && !UCataclysmSkillEffects::IsDead(Struck))
			{
				UCataclysmDebuffs::EndNecrosisLaidBy(Struck, Self);
			}
			UE_LOG(LogCataclysm, Verbose, TEXT("'%s' tore a Necrosis out of %s and laid one %.1f times as strong on %s."),
				   *SkillName, *GetNameSafe(Struck), MovedNecrosisTimes, *GetNameSafe(Other));
			return;
		}
	}
}

void UCataclysmStrikeSkill::ActOnALandedBlow(AActor* Target, float PercentThisBlow, float Dealt, bool bCritical,
											 const FCataclysmHitDelivery& Delivery)
{
	if (Dealt > 0.0f)
	{
		LeaveAWoundIn(Target, PercentThisBlow, Delivery);
	}
	TearTheNecrosisOutOf(Target, bCritical);
}

const TCHAR* UCataclysmStrikeSkill::StrikeFromOwnGroundMetresStat = TEXT("strike_from_own_ground_metres");
const TCHAR* UCataclysmStrikeSkill::StrikeFromOwnGroundPercentStat = TEXT("strike_from_own_ground_percent");

float UCataclysmStrikeSkill::StrikesFromOwnGroundWithinCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Molten Cleave and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeFromOwnGroundMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

float UCataclysmStrikeSkill::StrikesFromOwnGroundPercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as the one above. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeFromOwnGroundPercentStat), SkillTags, 0.0f)) : 0.0f;
}

TArray<FVector> UCataclysmStrikeSkill::MiddlesOfOwnGroundNear(const FVector& Apex) const
{
	TArray<FVector> Middles;
	const float WithinCm = StrikesFromOwnGroundWithinCm();
	const AActor* const Self = Avatar();
	UWorld* const World = GetWorld();
	if (WithinCm <= 0.0f || !Self || !World)
	{
		return Middles;
	}
	// "ITS OWN SLAG": what this skill's row itself leaves, of this user's, whichever use of it or gadget's copy left it. The
	// key a patch merges by says both, and a zone another row gave the skill carries a key of its own.
	const FName Key = MergeKeyFor(OwnGroundSource);
	for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
	{
		if (!IsValid(*Zone) || Zone->GetOwner() != Self || Zone->MergesAs != Key)
		{
			continue;
		}
		const FVector Middle = (Zone->GetActorLocation() + Zone->FarEnd) * 0.5f;
		if (FVector::Dist2D(Middle, Apex) <= WithinCm)
		{
			Middles.Add(Middle);
		}
	}
	Middles.Sort([&Apex](const FVector& A, const FVector& B)
	{
		return FVector::DistSquared2D(A, Apex) < FVector::DistSquared2D(B, Apex);
	});
	return Middles;
}

const TCHAR* UCataclysmStrikeSkill::StrikeCarriesYouToLastStrikerMetresStat =
	TEXT("strike_carries_you_to_last_striker_metres");

float UCataclysmStrikeSkill::CarriesYouToLastStrikerCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Searing Hook and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeCarriesYouToLastStrikerMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

bool UCataclysmStrikeSkill::StandWithinReachOf(AActor* Enemy)
{
	AActor* const Self = Avatar();
	if (!Self || !IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || AtNoHealth(Enemy)
		|| !UCataclysmTargeting::IsHostileTo(Enemy, Self) || !UCataclysmMovement::CanSee(Self, Enemy))
	{
		return false;
	}
	if (FVector::Dist2D(Self->GetActorLocation(), Enemy->GetActorLocation()) > SwingReachCm()
		&& !UCataclysmMovement::PlaceBesideInSight(Self, Enemy))
	{
		return false;
	}
	const FVector Toward = Enemy->GetActorLocation() - Self->GetActorLocation();
	if (!FVector(Toward.X, Toward.Y, 0.0f).IsNearlyZero())
	{
		Self->SetActorRotation(FRotator(0.0f, Toward.Rotation().Yaw, 0.0f));
	}
	return true;
}

void UCataclysmStrikeSkill::GoToTheLastStriker()
{
	WentTo.Reset();
	const AActor* const Self = Avatar();
	const UCataclysmAbilitySystemComponent* const Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	// A USE CAST FROM ANOTHER PLACE CARRIES NOBODY: a gadget's copy, a trap's, a shadow image's.
	const float WithinCm = Self && Mine && !bFreeRepeatHasOrigin ? CarriesYouToLastStrikerCm() : 0.0f;
	AActor* const Striker = WithinCm > 0.0f ? Mine->LastToLandAHit() : nullptr;
	const FVector From = Self ? Self->GetActorLocation() : FVector::ZeroVector;
	if (Striker && FVector::Dist2D(Self->GetActorLocation(), Striker->GetActorLocation()) <= WithinCm
		&& StandWithinReachOf(Striker))
	{
		WentTo = Striker;
		if (FVector::Dist2D(From, Self->GetActorLocation()) > SeenAsAStepCm)
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Step, From, Self->GetActorLocation(), Self);
		}
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' goes to %s, the last to hit its user."), *SkillName, *GetNameSafe(Striker));
	}
}

void UCataclysmStrikeSkill::GoToTheNearestEnemy()
{
	UCataclysmAbilitySystemComponent* const Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	// "WHEN YOU USE": not a free repeat. AND NOT A STRIKE THAT STARTS SOMEWHERE ELSE, from a minion or driven into the ground
	// at the aim: where its user stands does not change whom that one reaches.
	if (!Mine || WentTo.IsValid() || bFreeRepeat || bStrikesAtAFixedPoint || StartsElsewhere())
	{
		return;
	}
	AActor* const Nearest = UCataclysmFreefall::WhereTo(Mine, SkillTags, SwingReachCm());
	const FVector From = Nearest ? Avatar()->GetActorLocation() : FVector::ZeroVector;
	if (Nearest && StandWithinReachOf(Nearest))
	{
		WentTo = Nearest;
		if (!Avatar()->GetActorLocation().Equals(From))
		{
			UCataclysmFreefall::NoteMoved(Mine);
		}
	}
}

const TCHAR* UCataclysmStrikeSkill::CashInDealtToStruckPercentStat = TEXT("cash_in_dealt_to_struck_percent");

float UCataclysmStrikeSkill::CashInDealtToStruckPercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Quietus and no other skill. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(CashInDealtToStruckPercentStat), SkillTags, 0.0f)) : 0.0f;
}

void UCataclysmStrikeSkill::DealTheCashInToTheStruck(const TArray<AActor*>& Landed)
{
	CashInSentAtTheStruck = 0.0f;
	AActor* Self = Avatar();
	const float Percent = CashInDealtToStruckPercent();
	if (!Self || Percent <= 0.0f || DamageCashedIn <= 0.0f)
	{
		return;
	}

	// "THE ENEMY YOU STRIKE" IS ONE ENEMY: the nearest the blow landed on that still lives. Quietus strikes one, so this
	// chooses only for a use some other row widened. A judgement of the building session.
	for (AActor* Struck : Landed)
	{
		if (!IsValid(Struck) || UCataclysmSkillEffects::IsDead(Struck) || AtNoHealth(Struck))
		{
			continue;
		}
		// ONE MORE HIT OF THIS SKILL, through `ApplyDirectDamage`, so the figure is not priced by the user's modifiers a
		// second time: the ailments it is a share of were. "THAT ADDED DAMAGE CANNOT BE A CRITICAL STRIKE." It leeches
		// nothing, as the ailments' own damage does not, and carries no weapon sub-type, so what is sent is the share the
		// sentence states. The skill earns what it takes.
		FCataclysmHitDelivery Delivery;
		Delivery.Skill = this;
		Delivery.UseNumber = UseNumber; // D1-1: this use's blow.
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotLeech = true;
		Delivery.bCarriesNoWeaponSubType = true;
		Delivery.SkillRowToCredit = UCataclysmSkillLevels::RowThatLevels(this);
		CashInSentAtTheStruck = DamageCashedIn * Percent / 100.0f;
		UCataclysmSkillEffects::ApplyDirectDamage(Self, Struck, CashInSentAtTheStruck, Delivery);
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' dealt %s %.0f%% of the %.0f its cash-in dealt."), *SkillName,
			   *GetNameSafe(Struck), Percent, DamageCashedIn);
		return;
	}
}

float UCataclysmStrikeSkill::LineReachCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `ThrownReachCm` is: the row names Rending Strike's tag set, so it reaches that
	// skill and no other. A sum of the rows, so two items' lines add (the owner's rule of 2026-12-05).
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeLineMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::TerrainThicketLineMetresStat = TEXT("terrain_thicket_line_metres");

float UCataclysmStrikeSkill::ThicketLineCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Thicket and no other strike that leaves terrain.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(TerrainThicketLineMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::GroundForwardLineMetresStat = TEXT("ground_forward_line_metres");

float UCataclysmStrikeSkill::GroundForwardLineCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Molten Cleave and no other strike that leaves ground.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(GroundForwardLineMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

ACataclysmGroundZone* UCataclysmStrikeSkill::LeaveStrikeGround(const FVector& Feet, const FVector& Ahead)
{
	FVector Way = Ahead;
	Way.Z = 0.0f;
	Way = Way.GetSafeNormal();
	const float HalfWidthCm = ScaledGroundRadiusCm();

	// A ROW'S FORWARD LINE FIRST (DEM-GAX-H-1, 2026-12-18): its rounded near end at the feet and its far end placed so
	// the line is the row's length from end to end.
	const float ForwardCm = GroundForwardLineCm();
	if (ForwardCm > 0.0f && !Way.IsNearlyZero() && Params.LeavesGround())
	{
		const float LineCm = FMath::Max(0.0f, ForwardCm - 2.0f * HalfWidthCm);
		const FVector Near = Feet + Way * HalfWidthCm;
		return LeaveGroundAlong(Near, Near + Way * LineCm);
	}

	// THEN THE ROW'S OWN LINE ACROSS ITS ARC (`GroundAcrossArc`, Molten Cleave, 2026-12-18): from one end of the swing's
	// arc to the other, at its reach. The coordinating session's ruling of 2026-12-18 (reading A): "The arc drags a
	// line ... behind it" has the arc as its subject, so the line follows the axe head's path across the swing at the
	// swing's reach. Half-width `GroundRadius`, which Molten Cleave's row is to state as 1.5 m.
	if (Params.bGroundAcrossArc && !Way.IsNearlyZero() && Params.LeavesGround())
	{
		const float ReachCm = ScaledRadiusCm();
		const float HalfAngle = Params.AngleDegrees * 0.5f;
		const FVector OneEnd = Feet + Way.RotateAngleAxis(-HalfAngle, FVector::UpVector) * ReachCm;
		const FVector OtherEnd = Feet + Way.RotateAngleAxis(HalfAngle, FVector::UpVector) * ReachCm;
		return LeaveGroundAlong(OneEnd, OtherEnd);
	}

	return LeaveGroundAt(Feet);
}

const TCHAR* UCataclysmStrikeSkill::StrikeRollsOutAsARingStat = TEXT("strike_rolls_out_as_a_ring");

bool UCataclysmStrikeSkill::RollsOutAsARing() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `LineReachCm` is: the row names Requiem's tag set, so it reaches that skill
	// and no other.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(StrikeRollsOutAsARingStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmStrikeSkill::BeginTheRing()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	StopTheRing();

	// FROM WHERE THE USE IS CAST, as the swing it replaces would have struck from (judgement (b), accepted 2026-12-14).
	RingCentre = CastOrigin();
	RingBeganAtSeconds = World->GetTimeSeconds();

	// THE 20 METRES GROW AS THE ROW'S OWN RADIUS GROWS WITH AREA OF EFFECT (judgement (a), accepted 2026-12-14): by the
	// same ratio, so a character whose area of effect makes Requiem's 14 m 21 m sends its ring 30 m.
	const float Grown = Params.RadiusCm > 0.0f ? ScaledRadiusCm() / Params.RadiusCm : 1.0f;
	RingFullReachCm = RingReachCm * FMath::Max(0.0f, Grown);
	bRingTravelling = true;

	// THE STRIKE'S OWN EFFECT, ONCE, AT THE RING'S FULL REACH: no new art for the ring. A judgement of the building
	// session.
	if (AActor* Self = Avatar())
	{
		UCataclysmStrikeEffect::PlayAt(Self, RingCentre, AimDirection(),
									   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), RingFullReachCm);
	}

	World->GetTimerManager().SetTimer(RingTimer, this, &UCataclysmStrikeSkill::TravelTheRing, RingTickSeconds,
									  /*bLoop=*/true, /*InFirstDelay=*/RingTickSeconds);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' rolled out as a ring, %.0fcm in %.1f seconds."), *SkillName,
		   RingFullReachCm, RingSeconds);
}

void UCataclysmStrikeSkill::TravelTheRing()
{
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	if (!World || !Self || !bRingTravelling || !IsActive())
	{
		StopTheRing();
		return;
	}

	// HOW FAR THE EDGE HAS COME, from the world's clock, so a late tick strikes everything the edge passed meanwhile.
	const float Fraction = FMath::Clamp(
		static_cast<float>((World->GetTimeSeconds() - RingBeganAtSeconds) / RingSeconds), 0.0f, 1.0f);
	const float EdgeCm = RingFullReachCm * Fraction;

	// EACH ENEMY ONCE: one the edge has reached and the ring has not struck.
	TArray<AActor*> Reached;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, RingCentre, EdgeCm))
	{
		if (!RingStruck.Contains(Enemy))
		{
			RingStruck.Add(Enemy);
			Reached.Add(Enemy);
		}
	}

	if (!Reached.IsEmpty())
	{
		// THE SWING'S OWN BLOW AND WHAT IT CARRIES, on what the edge reached: the hit at the use's figure, its Fervour
		// scaling fixed at the cast (`FervourSpentThisUse`), the burn it consumes, and the effects the row names
		// (Requiem's Cripple) on each it landed on, as `SwingOnce` lays them.
		TGuardValue<bool> ForTheRing(bStrikingForTheRing, true);
		const TArray<AActor*> Consumed = ConsumeBurnFrom(Reached);
		HitScaledSharingWithAllies(Reached, Consumed, TArray<AActor*>());
		IgniteAroundConsumed(Consumed);
		for (AActor* Target : Reached)
		{
			if (IsValid(Target) && BlowLandedOn(Target))
			{
				ApplyNamedEffectsTo(Target);
			}
		}
	}

	// A BLOW ABOVE MAY HAVE ENDED THE USE; then `EndAbility` has stopped the ring already.
	if (Fraction >= 1.0f && bRingTravelling)
	{
		StopTheRing();
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UCataclysmStrikeSkill::StopTheRing()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RingTimer);
	}
	bRingTravelling = false;
	RingStruck.Reset();
}

const TCHAR* UCataclysmStrikeSkill::StrikeHaulsOneAtATimeSecondsStat = TEXT("strike_hauls_one_at_a_time_seconds");

float UCataclysmStrikeSkill::HaulsOneAtATimeSeconds() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Last Toll's tag set, so it reaches that skill and no other.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeHaulsOneAtATimeSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

void UCataclysmStrikeSkill::BeginTheHauls(const TArray<AActor*>& Caught)
{
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	if (!World || !Self)
	{
		return;
	}
	StopTheHauls();

	// NEAREST THE CASTER FIRST, measured where it stands as the whip cracks.
	const FVector Feet = Self->GetActorLocation();
	TArray<AActor*> InTurn = Caught;
	InTurn.RemoveAll([](const AActor* Enemy) { return !IsValid(Enemy); });
	InTurn.Sort([&Feet](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Feet) < FVector::DistSquared(B.GetActorLocation(), Feet);
	});
	for (AActor* Enemy : InTurn)
	{
		HaulQueue.Add(Enemy);
	}
	if (HaulQueue.IsEmpty())
	{
		return;
	}
	HaulsBeganAtSeconds = World->GetTimeSeconds();
	HaulSeconds = HaulsOneAtATimeSeconds();
	HaulsMade = 0;
	bHauling = true;
	World->GetTimerManager().SetTimer(HaulTimer, this, &UCataclysmStrikeSkill::HaulTheNext, HaulTickSeconds,
									  /*bLoop=*/true, /*InFirstDelay=*/HaulTickSeconds);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' hauls %d enemies one at a time over %.1f seconds."), *SkillName,
		   HaulQueue.Num(), HaulSeconds);
}

void UCataclysmStrikeSkill::HaulTheNext()
{
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	if (!World || !Self || !bHauling || !IsActive())
	{
		StopTheHauls();
		return;
	}

	// HOW MANY TURNS HAVE COME, from the world's clock, so a late look strikes every enemy whose turn passed meanwhile:
	// the first at `HaulSeconds / caught`, the last at `HaulSeconds`.
	const int32 Caught = HaulQueue.Num();
	const double Elapsed = World->GetTimeSeconds() - HaulsBeganAtSeconds;
	const int32 Due = HaulSeconds > 0.0f
		? FMath::Clamp(FMath::FloorToInt(static_cast<float>(Elapsed) * Caught / HaulSeconds + KINDA_SMALL_NUMBER), 0,
					   Caught)
		: Caught;
	while (bHauling && HaulsMade < Due)
	{
		AActor* Enemy = HaulQueue[HaulsMade].Get();
		++HaulsMade;
		// ONE DEAD BEFORE ITS TURN IS PASSED OVER; every other is struck where it stands, the pull its blow carries
		// bringing it to the caster's feet unless the pull refuses or shortens.
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy))
		{
			continue;
		}
		// THE SWING'S OWN BLOW AND WHAT IT CARRIES, on this enemy alone, as the ring strikes what its edge reaches.
		TGuardValue<bool> ForTheHauls(bStrikingForTheHauls, true);
		const TArray<AActor*> One = {Enemy};
		const TArray<AActor*> Consumed = ConsumeBurnFrom(One);
		HitScaledSharingWithAllies(One, Consumed, TArray<AActor*>());
		IgniteAroundConsumed(Consumed);
		if (IsValid(Enemy) && BlowLandedOn(Enemy))
		{
			ApplyNamedEffectsTo(Enemy);
		}
	}

	// A BLOW ABOVE MAY HAVE ENDED THE USE; then `EndAbility` has stopped the hauls already.
	if (bHauling && HaulsMade >= Caught)
	{
		StopTheHauls();
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UCataclysmStrikeSkill::StopTheHauls()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HaulTimer);
	}
	bHauling = false;
	HaulQueue.Reset();
}

const TCHAR* UCataclysmStrikeSkill::SlamOpensBowlsInALineStat = TEXT("slam_opens_bowls_in_a_line");

int32 UCataclysmStrikeSkill::BowlsInALineWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Break the World's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0, FMath::FloorToInt(Mine->StatForSkill(FName(SlamOpensBowlsInALineStat), SkillTags, 0.0f)))
		: 0;
}

void UCataclysmStrikeSkill::BeginTheBowls(int32 Count)
{
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	if (!World || !Self || Count <= 0)
	{
		return;
	}
	StopTheBowls();

	// ALONG THE FACING THE SWING CONNECTS WITH, as the ridge below it takes: the aim for a use cast from another place.
	BowlsFrom = CastOrigin();
	FVector Way = StartsElsewhere() ? AimDirection() : Self->GetActorForwardVector();
	Way.Z = 0.0f;
	BowlsAhead = Way.IsNearlyZero() ? FVector::ForwardVector : Way.GetSafeNormal();
	BowlsToOpen = Count;
	BowlsOpened = 0;
	BowlBlowsStruck = 0;
	bBowlsOpening = true;

	// THE FIRST BOWL'S PIT ENDS WHAT EARLIER USES LEFT under `only_one_persistent_area`, and this use's later bowls end
	// none of this use's own (ruled 2026-12-19).
	TerrainKeptByThisUse.Reset();

	// THE SWING HAS BEEN MADE: the bowls are what it does.
	++SwingsMade;

	World->GetTimerManager().SetTimer(BowlTimer, this, &UCataclysmStrikeSkill::OpenTheNextBowl, BowlEverySeconds,
									  /*bLoop=*/true, /*InFirstDelay=*/BowlEverySeconds);
	OpenTheNextBowl();
}

void UCataclysmStrikeSkill::OpenTheNextBowl()
{
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	if (!World || !Self || !bBowlsOpening || !IsActive())
	{
		StopTheBowls();
		return;
	}

	const FVector Centre = BowlsFrom + BowlsAhead * (BowlFirstCentreCm + BowlSpacingCm * BowlsOpened);
	++BowlsOpened;

	// THE PIT, the row's own terrain at a share of its size: 6 of Break the World's 12 metres.
	if (Params.TerrainSizeCm > 0.0f)
	{
		if (ACataclysmTerrain* Pit = LeaveTerrainAlong(Centre, Centre, BowlRadiusCm / Params.TerrainSizeCm))
		{
			TerrainKeptByThisUse.Add(Pit);
		}
	}

	// EACH ENEMY ONCE A USE, unless the skill can shotgun: the bowls are copies in space (ruled 2026-12-19).
	const bool bShotguns = CanShotgun();
	const float ReachCm = BowlRadiusCm * AreaOfEffectMultiplier();
	TArray<AActor*> Reached;
	TArray<AActor*> Landed;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Centre, ReachCm))
	{
		if (bShotguns || !BowlsStruck.Contains(Enemy))
		{
			BowlsStruck.AddUnique(Enemy);
			Reached.Add(Enemy);
		}
	}

	if (!Reached.IsEmpty())
	{
		// THE SWING'S OWN BLOW AND WHAT IT CARRIES, as the ring strikes it: the burn it consumes, the hit at the use's
		// figure with its knockdown, and the effects the row names on each it landed on.
		BowlBlowsStruck += Reached.Num();
		const TArray<AActor*> Consumed = ConsumeBurnFrom(Reached);
		HitScaledSharingWithAllies(Reached, Consumed, TArray<AActor*>());
		IgniteAroundConsumed(Consumed);
		for (AActor* Target : Reached)
		{
			if (IsValid(Target) && BlowLandedOn(Target))
			{
				Landed.Add(Target);
			}
		}
		for (AActor* Target : Landed)
		{
			ApplyNamedEffectsTo(Target);
		}
	}

	// THE STRIKE'S OWN EFFECT AT EACH BOWL. NOT FOR A SKILL WITH EFFECTS OF ITS OWN: the pit above has drawn the floor falling in
	// (`ACataclysmTerrain::WearTheLookOf`), and here only what it struck is still to be drawn.
	if (!DrawsItsOwnEffects())
	{
		UCataclysmStrikeEffect::PlayAt(Self, Centre, BowlsAhead,
									   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), ReachCm);
	}
	else
	{
		DrawOnTheStruck(Landed, Centre);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' opened bowl %d of %d, striking %d."), *SkillName, BowlsOpened,
		   BowlsToOpen, Reached.Num());

	// A BLOW ABOVE MAY HAVE ENDED THE USE; then `EndAbility` has stopped the bowls already.
	if (BowlsOpened >= BowlsToOpen && bBowlsOpening)
	{
		StopTheBowls();
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UCataclysmStrikeSkill::StopTheBowls()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BowlTimer);
	}
	bBowlsOpening = false;
	BowlsStruck.Reset();
	TerrainKeptByThisUse.Reset();
}

const TCHAR* UCataclysmStrikeSkill::StrikePullsYouToFarthestStat = TEXT("strike_pulls_you_to_farthest");

bool UCataclysmStrikeSkill::PullsYouToTheFarthest() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Soul Lash's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(StrikePullsYouToFarthestStat), SkillTags, 0.0f) > 0.0f;
}

// ==========================================================================
// Emberpierce from behind moves you behind the next enemy: DEM-DAG-H-2
// ==========================================================================

const TCHAR* UCataclysmStrikeSkill::RearHitMovesBehindNextMetresStat = TEXT("rear_hit_moves_behind_next_metres");

float UCataclysmStrikeSkill::MovesBehindNextCmWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Emberpierce's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(RearHitMovesBehindNextMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

bool UCataclysmStrikeSkill::MoveBehindTheNextAfterARearBlow()
{
	MovedBehindLastSwing.Reset();
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	// NOR FOR A COPY CAST FROM ANOTHER PLACE, which never moves the player (2026-12-23).
	if (!Self || !World || !bRearBlowLandedThisSwing || bFreeRepeatHasOrigin)
	{
		return false;
	}
	const float ReachCm = MovesBehindNextCmWithRows();
	if (ReachCm <= 0.0f)
	{
		return false;
	}

	// "THE NEAREST OTHER ENEMY WITHIN 6 METERS": living, measured from the user's place along the floor, and none the
	// swing sent a blow at (a judgement of the proposal).
	const FVector Here = Self->GetActorLocation();
	TArray<AActor*> Others;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Here, ReachCm))
	{
		if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && !StruckThisSwing.Contains(Enemy)
			&& FVector::Dist2D(Here, Enemy->GetActorLocation()) <= ReachCm)
		{
			Others.Add(Enemy);
		}
	}
	Others.StableSort([&Here](const AActor& A, const AActor& B)
	{
		return FVector::Dist2D(Here, A.GetActorLocation()) < FVector::Dist2D(Here, B.GetActorLocation());
	});

	// BEHIND THE NEAREST ONE THE USER MAY GO TO. The player pressed an attack and not a move, so an enemy the user cannot
	// see is passed over for the next nearest, and so is a place in a chasm or out of a 1 On 1 arena; with none the user
	// stays (ruled by the coordinating session on 2026-12-21). The move is noted there, once, as an instant one, so the
	// movement sampler does not count it as ground walked.
	for (AActor* Next : Others)
	{
		if (UCataclysmMovement::PlaceBehindInSight(Self, Next))
		{
			MovedBehindLastSwing = Next;
			DrawItsOwnEffects(ECataclysmVisualMoment::Step, Here, Self->GetActorLocation(), Self);
			UE_LOG(LogCataclysm, Verbose, TEXT("'%s' landed from behind and moved its user behind '%s'."), *SkillName,
				   *Next->GetName());
			return true;
		}
	}
	return false;
}

const TCHAR* UCataclysmStrikeSkill::StrikeFinalHitReachesStruckMetresStat =
	TEXT("strike_final_hit_reaches_struck_metres");

float UCataclysmStrikeSkill::FinalHitReachesStruckCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Annihilator's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeFinalHitReachesStruckMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::StrikeRecallsTheThrownAxeMetresStat = TEXT("strike_recalls_the_thrown_axe_metres");

const TCHAR* UCataclysmStrikeSkill::StrikeSpinLeftWhereCastStat = TEXT("strike_spin_left_where_cast");

bool UCataclysmStrikeSkill::SpinIsLeftWhereCast() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Whirlwind of Steel's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(StrikeSpinLeftWhereCastStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmStrikeSkill::LetTheStormsUserGo()
{
	bStormLetItsUserGo = true;

	// THE SKILL-USE SLOW, AS FAR AS THIS USE HOLDS IT: its swing's own time still runs out as any swing's does.
	NoteTheActIsOver();

	// AND THE OTHER SKILLS WAIT NO LONGER FOR THIS RUN. Only a player's press noted it (`CommitAndBegin`); for anybody
	// else this removes nothing.
	if (UCataclysmAbilitySystemComponent* User =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
	{
		User->NoteSkillUseEnded(GetCurrentAbilitySpecHandle());
	}
	UE_LOG(LogCataclysm, Log, TEXT("'%s' was left as a storm at (%.0f, %.0f), and let its user go."), *SkillName,
		   FixedStrikePoint.X, FixedStrikePoint.Y);
}

float UCataclysmStrikeSkill::RecallsTheThrownAxeCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Sundering Arc's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeRecallsTheThrownAxeMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

UCataclysmProjectileSkill* UCataclysmStrikeSkill::ThrownAxeInFlight() const
{
	UAbilitySystemComponent* Holding = GetAbilitySystemComponentFromActorInfo();
	if (!Holding)
	{
		return nullptr;
	}
	// "YOUR SPINNING AXE": a skill of THIS skill's weapon, from the Special slot, that throws a weapon that comes back.
	// The weapon is the `Item.Weapon.*` tag this skill carries; a skill carrying none recalls nothing.
	const FGameplayTag WeaponRoot = FGameplayTag::RequestGameplayTag(FName(TEXT("Item.Weapon")), /*ErrorIfNotFound=*/false);
	const FGameplayTag Special = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Special);
	FGameplayTag Weapon;
	for (const FGameplayTag& Each : SkillTags)
	{
		if (WeaponRoot.IsValid() && Each.MatchesTag(WeaponRoot) && Each != WeaponRoot)
		{
			Weapon = Each;
			break;
		}
	}
	if (!Weapon.IsValid() || !Special.IsValid())
	{
		return nullptr;
	}
	for (const FGameplayAbilitySpec& Spec : Holding->GetActivatableAbilities())
	{
		UCataclysmProjectileSkill* Thrower = Cast<UCataclysmProjectileSkill>(Spec.GetPrimaryInstance());
		if (Thrower && Spec.IsActive() && Thrower->Params.bReturns && Thrower->SkillTags.HasTagExact(Weapon)
			&& Thrower->SkillTags.HasTagExact(Special) && IsValid(Thrower->InFlight) && !Thrower->InFlight->bFinished)
		{
			return Thrower;
		}
	}
	return nullptr;
}

const TCHAR* UCataclysmStrikeSkill::StrikeDragsTheSplinteredWithinMetresStat =
	TEXT("strike_drags_the_splintered_within_metres");
const TCHAR* UCataclysmStrikeSkill::StrikeDragsTheSplinteredMetresStat = TEXT("strike_drags_the_splintered_metres");
const TCHAR* UCataclysmStrikeSkill::StrikeDragsItsTargetFromMetresStat = TEXT("strike_drags_its_target_from_metres");
const TCHAR* UCataclysmStrikeSkill::StrikeAlsoCutsSplinteredWithinMetresStat =
	TEXT("strike_also_cuts_splintered_within_metres");
const TCHAR* UCataclysmStrikeSkill::StrikeAlsoCutsSplinteredPercentStat = TEXT("strike_also_cuts_splintered_percent");
const TCHAR* UCataclysmStrikeSkill::StrikeAlsoCutsSplinteredMostStat = TEXT("strike_also_cuts_splintered_most");
const TCHAR* UCataclysmStrikeSkill::KillFrightensWithinMetresStat = TEXT("kill_frightens_within_metres");
const TCHAR* UCataclysmStrikeSkill::KillFrightensSecondsStat = TEXT("kill_frightens_seconds");

void UCataclysmStrikeSkill::AlsoCutTheSplintered(const TArray<AActor*>& StruckByTheSwing, float SwingsPercent)
{
	AActor* Self = Avatar();
	const float WithinCm = FromWornRows(StrikeAlsoCutsSplinteredWithinMetresStat) * 100.0f;
	const float Percent = SwingsPercent * FromWornRows(StrikeAlsoCutsSplinteredPercentStat) / 100.0f;
	const int32 Most = FMath::RoundToInt(FromWornRows(StrikeAlsoCutsSplinteredMostStat));
	const FGameplayTag Splinter = UCataclysmDebuffs::VoidSplinterTag();
	if (!Self || WithinCm <= 0.0f || Percent <= 0.0f || Most <= 0 || !Splinter.IsValid())
	{
		return;
	}
	// NEAREST FIRST, as the search returns them.
	TArray<AActor*> Cut = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, CastOrigin(), WithinCm);
	Cut.RemoveAll([&StruckByTheSwing, &Splinter](const AActor* Each)
	{
		return StruckByTheSwing.Contains(Each) || UCataclysmSkillEffects::IsDead(Each)
			|| !UCataclysmDebuffs::TagsOnActor(Each).HasTag(Splinter);
	});
	LeaveOutWhomAnotherCastStruck(Cut);
	if (Cut.Num() > Most)
	{
		Cut.SetNum(Most);
	}
	// WITH WHAT THE USE SPENT OR BOUGHT, AS THE STAB HAS IT, and struck from the same place (ruled by the coordinating session
	// 2026-12-23). A stab that struck nobody bought nothing, and then the figure kept is an earlier strike's.
	FCataclysmHitDelivery Delivery;
	Delivery.CritChancePercent = CritChancePercent;
	Delivery.SkillHealthCostPercent = LastHealthCostPercentOfMaximum;
	Delivery.IncreasedDamageBoughtPercent = StruckByTheSwing.IsEmpty() ? 0.0f : BoughtByTheLastStrike;
	Delivery.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	Delivery.DamageMultiplierSpent = LastNextUseMoreMultiplier;
	Delivery.bStruckFromAPoint = StartsElsewhere();
	Delivery.StruckFromPoint = CastOrigin();
	Delivery.Skill = this;
	Delivery.UseNumber = UseNumber;
	for (AActor* Each : Cut)
	{
		// ASKED AGAIN: a cut before this one may have killed it by what the user's gear does on a hit.
		if (IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each))
		{
			UCataclysmSkillEffects::ApplyHit(Self, Each, Percent, SkillTags, Delivery);
		}
	}
}

const TCHAR* UCataclysmStrikeSkill::SilenceEndsInAScreamWithinMetresStat = TEXT("silence_ends_in_a_scream_within_metres");
const TCHAR* UCataclysmStrikeSkill::SilenceScreamPercentStat = TEXT("silence_scream_percent");
const TCHAR* UCataclysmStrikeSkill::SilenceScreamsTakenMostStat = TEXT("silence_screams_taken_most");

namespace
{
	/** One use's silenced enemies, each until it has screamed, and how many screams each enemy has taken. BY VALUE, and nothing
	 *  is asked of the skill, whose use is over at once (`UCataclysmStrikeSkill::WatchForScreams`). */
	struct FScreamsOfOneUse
	{
		struct FSilenced
		{
			TWeakObjectPtr<AActor> Who;
			FVector At = FVector::ZeroVector;
		};
		TArray<FSilenced> Waiting;
		TMap<TWeakObjectPtr<AActor>, int32> Taken;
		TWeakObjectPtr<AActor> Caster;
		FCataclysmHitDelivery Delivery;
		FGameplayTagContainer Tags;
		float WithinCm = 0.0f;
		float Percent = 0.0f;
		int32 Most = 0;
		FTimerHandle Timer;

		/** False once nobody is left to scream, or nobody to deal the damage. */
		bool Ask()
		{
			AActor* const By = Caster.Get();
			if (!By || UCataclysmSkillEffects::IsDead(By))
			{
				return false;
			}
			for (int32 Index = 0; Index < Waiting.Num();)
			{
				AActor* const Who = Waiting[Index].Who.Get();
				const bool bAlive = Who && !UCataclysmSkillEffects::IsDead(Who);
				if (bAlive)
				{
					Waiting[Index].At = Who->GetActorLocation();
				}
				if (bAlive && UCataclysmSilence::IsSilenced(Who))
				{
					++Index;
					continue;
				}
				const FVector From = Waiting[Index].At;
				Waiting.RemoveAt(Index);
				for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(By->GetWorld(), By, From, WithinCm))
				{
					if (Near == Who || !IsValid(Near) || UCataclysmSkillEffects::IsDead(Near))
					{
						continue;
					}
					int32& Heard = Taken.FindOrAdd(Near);
					if (Heard < Most)
					{
						++Heard;
						UCataclysmSkillEffects::ApplyHit(By, Near, Percent, Tags, Delivery);
					}
				}
			}
			return !Waiting.IsEmpty();
		}
	};
}

void UCataclysmStrikeSkill::WatchForScreams(const TArray<AActor*>& Landed) const
{
	UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	const TSharedRef<FScreamsOfOneUse> Screams = MakeShared<FScreamsOfOneUse>();
	Screams->WithinCm = AreaFromWornRowsCm(SilenceEndsInAScreamWithinMetresStat);
	Screams->Percent = FromWornRows(SilenceScreamPercentStat);
	Screams->Most = FMath::RoundToInt(FromWornRows(SilenceScreamsTakenMostStat));
	if (!Mine || !World || Screams->WithinCm <= 0.0f || Screams->Percent <= 0.0f || Screams->Most <= 0)
	{
		return;
	}
	for (AActor* Each : Landed)
	{
		if (IsValid(Each) && UCataclysmSilence::IsSilenced(Each))
		{
			Screams->Waiting.Add({Each, Each->GetActorLocation()});
		}
	}
	if (Screams->Waiting.IsEmpty())
	{
		return;
	}
	Screams->Caster = Avatar();
	Screams->Tags = SkillTags;
	Screams->Delivery = FCataclysmHitDelivery::Area();
	Screams->Delivery.CritChancePercent = CritChancePercent;
	Screams->Delivery.Skill = this;
	Screams->Delivery.UseNumber = UseNumber;
	// HELD BY THE ABILITY SYSTEM AND NOT BY THIS SKILL, as `StrikeAgainLater`'s wait is.
	const TWeakObjectPtr<UWorld> In(World);
	World->GetTimerManager().SetTimer(Screams->Timer, FTimerDelegate::CreateWeakLambda(Mine, [In, Screams]()
	{
		if (Screams->Ask())
		{
			return;
		}
		// OVER. BY A COPY OF THE HANDLE: clearing the timer destroys this very lambda.
		if (UWorld* Where = In.Get())
		{
			FTimerHandle Timer = Screams->Timer;
			Where->GetTimerManager().ClearTimer(Timer);
		}
	}), SilenceAskedEverySeconds, /*bLoop=*/true);
}

namespace
{
	/** Lay the Void Splinter `Skill` lays, at its ordinary figures. */
	void SplinterBySkill(AActor& By, AActor& Each, const UGameplayAbility* Skill, const FGameplayTagContainer& Tags)
	{
		if (const FCataclysmAilmentKind* Splinter = UCataclysmAilments::KindNamedInASkillRow(TEXT("VoidSplinter")))
		{
			UCataclysmAilments::Apply(&By, &Each, *Splinter, /*Magnitude=*/1.0f, Skill, NAME_None, /*Seconds=*/0.0f, &Tags);
		}
	}

	/** Something a skill leaves standing for a while, which does one thing to each enemy that comes into it, once. BY VALUE, as
	 *  `FScreamsOfOneUse` is: the skill's use is over long before. Erasure's cut and Step Between's tear, 2026-12-23. */
	struct FStandingArea
	{
		TWeakObjectPtr<AActor> Caster;
		double EndsAtSeconds = 0.0;
		TFunction<TArray<AActor*>(AActor& By)> WhoIsIn;
		TFunction<void(AActor& By, AActor& Each)> Does;
		TSet<TWeakObjectPtr<AActor>> Inside;
		TSet<TWeakObjectPtr<AActor>> Done;

		/** To how many more it does it, and then it is over. */
		int32 Left = MAX_int32;

		/** What shows it (`ECataclysmVisualMoment::HoldsAPlace`). It goes WITH THE AREA, however that ends: its time, its last one, its floor. */
		TArray<TWeakObjectPtr<UObject>> Shown;

		FStandingArea() = default;
		FStandingArea(const FStandingArea&) = delete;
		FStandingArea& operator=(const FStandingArea&) = delete;
		~FStandingArea() { FCataclysmSkillVisuals::EndLasting(Shown); }

		/** False once its time is up, or it has done it to as many as it may, or nobody is left to have made it. */
		bool Ask()
		{
			AActor* const By = Caster.Get();
			const UWorld* const World = By ? By->GetWorld() : nullptr;
			if (!World || Left <= 0 || UCataclysmSkillEffects::IsDead(By) || World->GetTimeSeconds() > EndsAtSeconds)
			{
				return false;
			}
			TSet<TWeakObjectPtr<AActor>> Now;
			for (AActor* Each : WhoIsIn(*By))
			{
				if (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each))
				{
					continue;
				}
				Now.Add(Each);
				if (Left > 0 && !Inside.Contains(Each) && !Done.Contains(Each))
				{
					--Left;
					Done.Add(Each);
					Does(*By, *Each);
				}
			}
			Inside = MoveTemp(Now);
			return Left > 0;
		}

		static constexpr float AskedEverySeconds = 0.05f;

		/** Ask until it is over. */
		static void Stand(const TSharedRef<FStandingArea>& Area, UAbilitySystemComponent& HeldBy, UWorld& World)
		{
			FCataclysmUntilOver::Ask(HeldBy, World, AskedEverySeconds, [Area]() { return Area->Ask(); });
		}
	};

	/** The ground `Owner` left with the skill of `SkillRow` that is nearest to `Point`, or none. */
	ACataclysmGroundZone* NearestGroundLeftBy(const AActor* Owner, FName SkillRow, const FVector& Point)
	{
		ACataclysmGroundZone* Nearest = nullptr;
		UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
		{
			if (Zone->GetOwner() == Owner && !Zone->IsActorBeingDestroyed() && Zone->SkillRowItWasLeftWith == SkillRow
				&& (!Nearest || FVector::DistSquared2D(Zone->GetActorLocation(), Point)
									< FVector::DistSquared2D(Nearest->GetActorLocation(), Point)))
			{
				Nearest = *Zone;
			}
		}
		return Nearest;
	}

	/** The two skills whose ground the rows of others name. */
	const FName GravityWellRow(TEXT("Void_Staff_Support"));
	const FName AxisRow(TEXT("Void_Spear_Ultimate"));
}

const TCHAR* UCataclysmStrikeSkill::StrikeStaysSecondsStat = TEXT("strike_stays_seconds");
const TCHAR* UCataclysmStrikeSkill::StrikeStaysPercentStat = TEXT("strike_stays_percent");

void UCataclysmStrikeSkill::LeaveTheCutStanding(const FVector& Apex, float ReachCm, float SweptDegrees, bool bToTheBodyEdge,
												float Percent, bool bStruckSomebody) const
{
	UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	const float Seconds = FromWornRows(StrikeStaysSecondsStat);
	const float CutPercent = Percent * FromWornRows(StrikeStaysPercentStat) / 100.0f;
	if (!Mine || !World || !Self || Seconds <= 0.0f || CutPercent <= 0.0f)
	{
		return;
	}
	const TSharedRef<FStandingArea> Cut = MakeShared<FStandingArea>();
	Cut->Caster = Self;
	Cut->EndsAtSeconds = World->GetTimeSeconds() + Seconds;
	Cut->WhoIsIn = [Apex, Facing = AimDirection(), ReachCm, SweptDegrees, bToTheBodyEdge](AActor& By)
	{
		return UCataclysmTargeting::FindEnemiesInCone(By.GetWorld(), &By, Apex, Facing, ReachCm, SweptDegrees,
													  /*MaxTargets=*/0, bToTheBodyEdge);
	};
	// WITH WHAT THE SWING SPENT OR BOUGHT, so it is half of that swing. One that struck nobody bought nothing.
	Cut->Does = [CutPercent, Tags = SkillTags, Delivery = LaterBlowOfThisUse(bStruckSomebody)](AActor& By, AActor& Each)
	{
		UCataclysmSkillEffects::ApplyHit(&By, &Each, CutPercent, Tags, Delivery);
	};
	for (AActor* Each : Cut->WhoIsIn(*Self))
	{
		Cut->Inside.Add(Each);
	}
	FStandingArea::Stand(Cut, *Mine, *World);
}

const TCHAR* UCataclysmStrikeSkill::StrikeBindsSecondsStat = TEXT("strike_binds_seconds");
const TCHAR* UCataclysmStrikeSkill::StrikeBindsMostStat = TEXT("strike_binds_most");
const TCHAR* UCataclysmStrikeSkill::BoundSharePercentStat = TEXT("bound_share_percent");

void UCataclysmStrikeSkill::BindTheDragged(const TArray<AActor*>& Landed, const TMap<AActor*, FVector>& StoodAt) const
{
	UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const int32 Most = FMath::RoundToInt(FromWornRows(StrikeBindsMostStat));
	if (!Mine || Most < 2)
	{
		return;
	}
	// THE PLACE IS WHERE THE FARTHEST OF THEM STOOD, as `DragToTheFarthestOf` reads it.
	const FVector From = CastOrigin();
	FVector There = From;
	for (const AActor* Each : Landed)
	{
		const FVector* const Stood = StoodAt.Find(Each);
		if (Stood && FVector::DistSquared2D(From, *Stood) > FVector::DistSquared2D(From, There))
		{
			There = *Stood;
		}
	}
	TArray<AActor*> Bound = Landed;
	Bound.RemoveAll([](const AActor* Each)
	{
		return !IsValid(Each) || UCataclysmSkillEffects::IsDead(Each) || AtNoHealth(Each);
	});
	Bound.Sort([&There](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), There) < FVector::DistSquared2D(B.GetActorLocation(), There);
	});
	Bound.SetNum(FMath::Min(Bound.Num(), Most));
	Mine->BindTogether(Bound, FromWornRows(StrikeBindsSecondsStat), FromWornRows(BoundSharePercentStat), FName(*SkillName), LooksAs(),
					   TypeItsEffectsAreDrawnAs());
}

const TCHAR* UCataclysmStrikeSkill::StrikeLashesAddedByDeathsStat = TEXT("strike_lashes_added_by_deaths");

void UCataclysmStrikeSkill::OnSomeoneDiedDuringTheSpin(const FCataclysmDeathNotice& Notice)
{
	const AActor* Self = Avatar();
	if (!IsActive() || !Self || !IsValid(Notice.Victim) || Notice.Victim == Self
		|| LashesAddedByDeaths >= FMath::RoundToInt(FromWornRows(StrikeLashesAddedByDeathsStat))
		// THE ATTITUDE AND NOT `IsHostileTo`, which refuses the dead: the death is recorded by now, as for an aura's.
		|| UCataclysmTeams::AttitudeBetween(Self, Notice.Victim) != ETeamAttitude::Hostile
		|| FVector::Dist2D(Notice.Location, LastSwingApex) > SwingReachCm())
	{
		return;
	}
	++LashesAddedByDeaths;
	// THE END MOVES ON BY THE LASH ADDED. A spin whose timers are not set yet, or whose end is being reached now, counts what was
	// added when it sets them (`ActivateAbility`, `Finish`).
	UWorld* World = GetWorld();
	if (World && World->GetTimerManager().IsTimerActive(FinishTimer))
	{
		World->GetTimerManager().SetTimer(FinishTimer, this, &UCataclysmStrikeSkill::Finish,
			FMath::Max(0.0f, World->GetTimerManager().GetTimerRemaining(FinishTimer)) + SpinInterval, /*bLoop=*/false);
	}
}

void UCataclysmStrikeSkill::FrightenAfterAKill(const TArray<AActor*>& StruckByTheSwing)
{
	AActor* Self = Avatar();
	const float WithinCm = AreaFromWornRowsCm(KillFrightensWithinMetresStat);
	const float Seconds = FromWornRows(KillFrightensSecondsStat);
	if (!Self || WithinCm <= 0.0f || Seconds <= 0.0f)
	{
		return;
	}
	AActor* const* const Killed = StruckByTheSwing.FindByPredicate([this](const AActor* Struck)
	{
		return UCataclysmSkillEffects::IsDead(Struck) || AtNoHealth(Struck);
	});
	if (!Killed)
	{
		return;
	}
	const FVector Fell = IsValid(*Killed) ? (*Killed)->GetActorLocation() : CastOrigin();
	const AActor* NearestWhoRuns = nullptr;
	for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, CastOrigin(), WithinCm))
	{
		if (!UCataclysmSkillEffects::IsDead(Each) && !AtNoHealth(Each) && UCataclysmFear::ApplyFear(Self, Each, Seconds, CastOrigin())
			&& (!NearestWhoRuns || FVector::DistSquared2D(Each->GetActorLocation(), Fell)
									   < FVector::DistSquared2D(NearestWhoRuns->GetActorLocation(), Fell)))
		{
			NearestWhoRuns = Each;
		}
	}
	// ONCE, and only when somebody runs from it.
	if (NearestWhoRuns)
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Frightens, Fell, NearestWhoRuns->GetActorLocation());
	}
}

float UCataclysmStrikeSkill::DragsItsTargetFromCm() const
{
	return Params.MaxTargets == 1 ? FromWornRows(StrikeDragsItsTargetFromMetresStat) * 100.0f : 0.0f;
}

float UCataclysmStrikeSkill::SwingReachCm() const
{
	return FMath::Max3(ScaledRadiusCm(), RecalledAxeReachCm, OwnGroundReachCm);
}

const TCHAR* UCataclysmStrikeSkill::StrikeThrownReturnsStat = TEXT("strike_thrown_returns");

bool UCataclysmStrikeSkill::ThrownReturns() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Gravebell's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(StrikeThrownReturnsStat), SkillTags, 0.0f) > 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::StrikeWaveMetresStat = TEXT("strike_wave_metres");
const TCHAR* UCataclysmStrikeSkill::StrikeWaveDamagePercentStat = TEXT("strike_wave_damage_percent");

float UCataclysmStrikeSkill::WaveReachCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Grim Swath's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const float Metres = Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeWaveMetresStat), SkillTags, 0.0f)) : 0.0f;
	return FCataclysmRowAreas::GrownCm(FName(StrikeWaveMetresStat), Metres * 100.0f, *this);
}

float UCataclysmStrikeSkill::WaveDamagePercent() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeWaveDamagePercentStat), SkillTags, 0.0f)) : 0.0f;
}

void UCataclysmStrikeSkill::BeginTheWave(const FVector& Apex, const FVector& Facing, float SwingPercent,
										 const TArray<AActor*>& SwingStruck)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	StopTheWave();

	// FROM THE SWING'S OWN REACH TO THE WAVE'S, in the swing's own arc, from where the use was cast and toward where it
	// was aimed then: "on through its arc".
	WaveApex = Apex;
	WaveFacing = Facing;
	WaveFromCm = ScaledRadiusCm();
	WaveToCm = WaveReachCm();
	WaveArcDegrees = ArcDegrees();
	WavePercent = SwingPercent * WaveDamagePercent() / 100.0f;
	WaveBeganAtSeconds = World->GetTimeSeconds();

	// WHAT THE SWING STRUCK IS NOT STRUCK AGAIN by its wave: the swing struck it already, at the full figure.
	for (AActor* Struck : SwingStruck)
	{
		WaveStruck.Add(Struck);
	}
	bWaveTravelling = true;
	DrawTheWave();

	World->GetTimerManager().SetTimer(WaveTimer, this, &UCataclysmStrikeSkill::TravelTheWave, WaveTickSeconds,
									  /*bLoop=*/true, /*InFirstDelay=*/WaveTickSeconds);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' sent a wave on from %.0fcm to %.0fcm, for %.1f%%."), *SkillName,
		   WaveFromCm, WaveToCm, WavePercent);
}

void UCataclysmStrikeSkill::DrawTheWave() const
{
	if (!Avatar() || !DrawsItsOwnEffects())
	{
		return;
	}
	const FName Type = TypeItsEffectsAreDrawnAs();
	const FName Row = FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Wave)
		? LooksAs()
		: FCataclysmSkillVisuals::ForType(FCataclysmSkillVisuals::AnyStrike, Type);
	const FVector Toward = WaveApex + WaveFacing.GetSafeNormal2D() * WaveToCm;
	if (!FCataclysmSkillVisuals::HasFor(Row, ECataclysmVisualMoment::Wave))
	{
		DrawASweep(WaveApex, Toward, WaveToCm, /*bAllRound=*/WaveArcDegrees > 180.0f);
		return;
	}
	FCataclysmVisualPlace Place;
	Place.At = WaveApex;
	Place.Toward = Toward;
	Place.RadiusCm = WaveToCm;
	Place.Seconds = FMath::Max(0.0f, WaveToCm - WaveFromCm) / WaveSpeedCmPerSecond;
	Place.bFromADevice = CastingDevice() != nullptr;
	FCataclysmSkillVisuals::Play(Avatar(), Row, ECataclysmVisualMoment::Wave, Type, Place);
}

void UCataclysmStrikeSkill::TravelTheWave()
{
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	if (!World || !Self || !bWaveTravelling || !IsActive())
	{
		StopTheWave();
		return;
	}

	// HOW FAR THE EDGE HAS COME, from the world's clock, so a late tick strikes everything the edge passed meanwhile.
	const float Elapsed = static_cast<float>(World->GetTimeSeconds() - WaveBeganAtSeconds);
	const float EdgeCm = FMath::Min(WaveToCm, WaveFromCm + WaveSpeedCmPerSecond * Elapsed);

	// EACH ENEMY ONCE: one the edge has reached, inside the arc, that neither the swing nor the wave has struck.
	TArray<AActor*> Reached;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInCone(World, Self, WaveApex, WaveFacing, EdgeCm,
																	WaveArcDegrees, /*MaxTargets=*/0))
	{
		if (!WaveStruck.Contains(Enemy))
		{
			WaveStruck.Add(Enemy);
			Reached.Add(Enemy);
		}
	}

	if (!Reached.IsEmpty() && WavePercent > 0.0f)
	{
		// THE WAVE'S SHARE OF THE SWING'S FIGURE, and what the swing's blow carries on each it landed on.
		HitTargets(Reached, WavePercent);
		TArray<AActor*> Landed;
		for (AActor* Target : Reached)
		{
			if (IsValid(Target) && BlowLandedOn(Target))
			{
				Landed.Add(Target);
			}
		}
		DrawOnTheStruck(Landed, WaveApex);
		for (AActor* Target : Landed)
		{
			if (IsValid(Target))
			{
				ApplyNamedEffectsTo(Target);
			}
		}
	}

	// A BLOW ABOVE MAY HAVE ENDED THE USE; then `EndAbility` has stopped the wave already.
	if (EdgeCm >= WaveToCm && bWaveTravelling)
	{
		StopTheWave();
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UCataclysmStrikeSkill::StopTheWave()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaveTimer);
	}
	bWaveTravelling = false;
	WaveStruck.Reset();
}

const TCHAR* UCataclysmStrikeSkill::StrikeDealtByMinionMetresStat = TEXT("strike_dealt_by_minion_metres");

float UCataclysmStrikeSkill::DealtByMinionCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Mercy Stroke's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeDealtByMinionMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

bool UCataclysmStrikeSkill::FindTheMinionThatDealsIt(AActor*& Minion, AActor*& Target) const
{
	Minion = nullptr;
	Target = nullptr;
	const AActor* Self = Avatar();
	const float ReachCm = DealtByMinionCm();
	// THE PLAYER'S OWN USE ONLY: a free repeat or a gadget's copy is already struck from somewhere it was given.
	if (!Self || ReachCm <= 0.0f || bFreeRepeat || bFreeRepeatHasOrigin)
	{
		return false;
	}

	// "YOUR NEAREST MINION WITHIN 10 METERS": every creature the player commands, living, nearest first.
	const TArray<AActor*> Commanded = UCataclysmCommand::ThingsCommandedBy(Self, ReachCm);
	if (Commanded.IsEmpty())
	{
		return false;
	}
	AActor* Nearest = Commanded[0];

	// "AT THAT MINION'S TARGET": what its brain chooses now. None, and the player strikes as usual (judgement 3).
	const APawn* AsPawn = Cast<APawn>(Nearest);
	const ACataclysmEnemyController* Brain =
		AsPawn ? Cast<ACataclysmEnemyController>(AsPawn->GetController()) : nullptr;
	AActor* Chosen = Brain ? Brain->ChooseTarget() : nullptr;
	if (!IsValid(Chosen) || UCataclysmSkillEffects::IsDead(Chosen))
	{
		return false;
	}
	Minion = Nearest;
	Target = Chosen;
	return true;
}

void UCataclysmStrikeSkill::PullTheUserToTheFarthestOf(const TArray<AActor*>& Landed)
{
	// NOT FOR A COPY CAST FROM ANOTHER PLACE, which never moves the player (2026-12-23).
	AActor* Self = Avatar();
	if (!Self || bFreeRepeatHasOrigin)
	{
		return;
	}

	// THE FARTHEST ALONG THE GROUND FROM THE USER, of those the blow landed on and that still stand in the world.
	const FVector Here = Self->GetActorLocation();
	const AActor* Farthest = nullptr;
	double FarthestCm = -1.0;
	for (const AActor* Struck : Landed)
	{
		if (!IsValid(Struck))
		{
			continue;
		}
		const double Apart = FVector::Dist2D(Here, Struck->GetActorLocation());
		if (Apart > FarthestCm)
		{
			FarthestCm = Apart;
			Farthest = Struck;
		}
	}
	if (!Farthest || FarthestCm <= PulledShortOfCm)
	{
		return;
	}

	// ALONG THE GROUND TO `PulledShortOfCm` SHORT OF IT, through enemy bodies and stopped by a wall, as a player's Leap
	// or Blink is (ruled 2026-12-14). AND NEVER ENDING IN A CHASM: the player pressed an attack and not a move, so it ends
	// at the last point that is not over one (ruled by the coordinating session on 2026-12-21).
	FVector Toward = Farthest->GetActorLocation() - Here;
	Toward.Z = 0.0f;
	const FVector Delta = Toward.GetSafeNormal() * static_cast<float>(FarthestCm - PulledShortOfCm);
	UCataclysmMovement::BlinkThroughEnemiesAutomatically(Self, Delta);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' pulled its user %.0fcm toward %s."), *SkillName, Delta.Size(),
		   *GetNameSafe(Farthest));
}

int32 UCataclysmStrikeSkill::DragToTheFarthestOf(const TArray<AActor*>& Landed, const TMap<AActor*, FVector>& StoodAt)
{
	AActor* Self = Avatar();
	const FVector From = CastOrigin();
	const AActor* Farthest = nullptr;
	FVector There = FVector::ZeroVector;
	double FarthestCm = -1.0;
	for (const AActor* Struck : Landed)
	{
		const FVector* Stood = StoodAt.Find(Struck);
		const double Apart = Stood ? FVector::Dist2D(From, *Stood) : -1.0;
		if (Apart > FarthestCm)
		{
			FarthestCm = Apart;
			Farthest = Struck;
			There = *Stood;
		}
	}
	if (!Self || !Farthest)
	{
		return 0;
	}

	TArray<AActor*> Others = Landed;
	Others.RemoveAll([Farthest](const AActor* Each)
	{
		return Each == Farthest || !IsValid(Each) || UCataclysmSkillEffects::IsDead(Each);
	});
	const auto Away = [&There](const AActor& Each) { return FVector::DistSquared2D(Each.GetActorLocation(), There); };
	Others.Sort([&Away](const AActor& A, const AActor& B) { return Away(A) < Away(B); });
	// TO THE STRONGEST INSTEAD, WITH HEAVIEST BODY, and the farthest goes there too when it is not that one.
	const bool bTurnedRound = UCataclysmEnemyMoves::TurnsPullsRound(Self);
	const AActor* const Heaviest = bTurnedRound ? nullptr : UCataclysmEnemyMoves::HeaviestNear(Self, There);
	AActor* const AlsoPulled = Heaviest && Heaviest != Farthest ? Landed[Landed.IndexOfByKey(Farthest)] : nullptr;
	if (AlsoPulled && !UCataclysmSkillEffects::IsDead(AlsoPulled))
	{
		Others.Insert(AlsoPulled, 0);
	}
	FCataclysmPullRules Rules;
	Rules.EndsAgainst = Farthest;
	Rules.bCatchesOthers = Others.Num() > 1;
	int32 Dragged = 0;
	for (AActor* Each : Others)
	{
		Dragged += PullAndShowIt(Self, Each, There, Params.ForcedMovementDistanceCm, Rules) ? 1 : 0;
	}
	return Dragged;
}

const TCHAR* UCataclysmStrikeSkill::StrikeTurnsCarryYouMetresStat = TEXT("strike_turns_carry_you_metres");

float UCataclysmStrikeSkill::TurnCarriesYouCm() const
{
	// NOT BY A COPY CAST FROM ANOTHER PLACE, which never moves the player (the coordinating session, 2026-12-23).
	if (bFreeRepeatHasOrigin)
	{
		return 0.0f;
	}
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Pyroclasm's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeTurnsCarryYouMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

void UCataclysmStrikeSkill::CarryTheUserTowardTheNearest(float Cm)
{
	AActor* Self = Avatar();
	if (!Self || Cm <= 0.0f)
	{
		return;
	}

	// THE NEAREST LIVING ENEMY WITHIN `CarriedTowardReachCm`, the search answering nearest first.
	const FVector Here = Self->GetActorLocation();
	const AActor* Nearest = nullptr;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Here, CarriedTowardReachCm))
	{
		if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
		{
			Nearest = Enemy;
			break;
		}
	}
	if (!Nearest)
	{
		return;
	}

	// ALONG THE GROUND, THE STATED DISTANCE OR TO ITS CENTRE IF THAT IS NEARER: through enemy bodies, stopped by a wall,
	// and put beside a body it would end inside, as Soul Lash's move is. A spin standing on its nearest enemy therefore
	// stays beside it until that one dies, and then goes on to the next: "the spin travels through the pack". AND NEVER
	// ENDING IN A CHASM, as Soul Lash's move does not (ruled by the coordinating session on 2026-12-21).
	FVector Toward = Nearest->GetActorLocation() - Here;
	Toward.Z = 0.0f;
	const float Step = FMath::Min(Cm, static_cast<float>(Toward.Size()));
	if (Step <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	const FVector Delta = Toward.GetSafeNormal() * Step;
	UCataclysmMovement::BlinkThroughEnemiesAutomatically(Self, Delta);
	if (FVector::Dist2D(Here, Self->GetActorLocation()) > SeenAsAStepCm)
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Step, Here, Self->GetActorLocation(), Self);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' carried its user %.0fcm toward %s."), *SkillName, Step,
		   *GetNameSafe(Nearest));
}

const TCHAR* UCataclysmStrikeSkill::StrikeThrowsBeyondReachMetresStat = TEXT("strike_throws_beyond_reach_metres");

float UCataclysmStrikeSkill::ThrowsBeyondReachCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Bladestorm's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeThrowsBeyondReachMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

void UCataclysmStrikeSkill::ThrowABladeBeyondReach(float Cm, float Percent)
{
	// A NEW USE, A NEW RECORD: the first swing of a use is made with `SwingsMade` at nought, whichever way it began.
	if (SwingsMade == 0)
	{
		BladesThrownThisUse.Reset();
		ThrownAtThisUse.Reset();
	}
	AActor* Self = Avatar();
	if (!Self || Cm <= 0.0f)
	{
		return;
	}

	// THE NEAREST LIVING ENEMY BEYOND THE SWING'S REACH AND WITHIN `Cm`, the search answering nearest first, that no
	// blade of this use was thrown at -- unless the skill can shotgun, when every swing throws at the nearest.
	const bool bShotguns = CanShotgun();
	const FVector Here = CastOrigin();
	const float ReachCm = ScaledRadiusCm();
	AActor* Chosen = nullptr;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Here, Cm))
	{
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy)
			|| FVector::Dist2D(Enemy->GetActorLocation(), Here) <= ReachCm
			|| (!bShotguns && ThrownAtThisUse.Contains(TWeakObjectPtr<AActor>(Enemy))))
		{
			continue;
		}
		Chosen = Enemy;
		break;
	}
	if (!Chosen)
	{
		return;
	}

	FVector Along = Chosen->GetActorLocation() - Here;
	Along.Z = 0.0f;
	const float DistanceCm = Along.Size();
	const FVector Toward = Along.GetSafeNormal();
	if (Toward.IsNearlyZero())
	{
		return;
	}
	// THIS SKILL IS THE FIRING SKILL AND THE BLADE CARRIES ITS TAGS, as Parting Shot's bolts are loosed
	// (`UCataclysmMovementSkill::LooseBoltsAt`): it is priced as the swing and lays what the swing lays.
	ACataclysmProjectile* Blade = ACataclysmProjectile::Fire(
		Self, Here, Here + Toward * (DistanceCm + BladeReachPastCm), ACataclysmProjectile::DefaultBodyRadiusCm,
		BladeSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false, Percent, SkillTags, Params.bBurns,
		/*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, CritChancePercent, LastHealthCostPercentOfMaximum,
		/*InFiringSkill=*/this);
	if (!Blade)
	{
		return;
	}
	// THAT ENEMY AND NO OTHER, turning toward it as it flies; a blade that never touches it strikes nobody.
	Blade->StrikeOnly(Chosen);
	Blade->bDetonatesWhenItStops = false;
	FCataclysmSkillVisuals::BeginFlight(Self, *Blade, LooksAs(), TypeItsEffectsAreDrawnAs(), Blade->BodyRadiusCm, CastingDevice() != nullptr);
	BladesThrownThisUse.Add(Blade);
	ThrownAtThisUse.Add(Chosen);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' threw a blade at %s, %.0fcm away."), *SkillName, *GetNameSafe(Chosen),
		   DistanceCm);
}

TArray<AActor*> UCataclysmStrikeSkill::EnemiesInLine(const UWorld* World, const AActor* Self, const FVector& Apex,
													 const FVector& Aim, float ReachCm, float HalfWidthCm)
{
	if (!World || !Self || ReachCm <= 0.0f)
	{
		return {};
	}
	FVector Flat = Aim;
	Flat.Z = 0.0f;
	const FVector Along = Flat.GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		return {};
	}
	// STOPPED A HALF WIDTH SHORT, because `IsInLine` rounds each end by the half width: an enemy dead ahead is then
	// struck when its centre is within `ReachCm` of the apex, which is what "a 6 meter thrust" says. A reach shorter
	// than the half width is a circle of the half width at the apex.
	const FVector End = Apex + Along * FMath::Max(0.0f, ReachCm - HalfWidthCm);
	return UCataclysmTargeting::FindEnemiesInLine(World, Self, Apex, End, HalfWidthCm);
}

const TCHAR* UCataclysmStrikeSkill::StrikeThrownMetresStat = TEXT("strike_thrown_metres");

float UCataclysmStrikeSkill::ThrownReachCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `ArcAtLeastDegrees` is: the row names Shield Bash's tag set, so it reaches
	// that skill and no other.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeThrownMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::StrikeCastOnAimedEnemyMetresStat = TEXT("strike_cast_on_aimed_enemy_metres");

float UCataclysmStrikeSkill::CastOnAimedEnemyCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `ThrownReachCm` is: the row names Reaping Hour's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeCastOnAimedEnemyMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::StrikeCastAtAimMetresStat = TEXT("strike_cast_at_aim_metres");

float UCataclysmStrikeSkill::CastAtAimCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `CastOnAimedEnemyCm` is: the row names Warlord's Decree's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeCastAtAimMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

FVector UCataclysmStrikeSkill::SwingApex()
{
	bCentredOnAnEnemy = false;
	LastEnemyCastOn.Reset();

	// THE POINT THE PRESS FIXED (`StrikeCastAtAimMetresStat`, WAR-GS-U-3): the strike goes off there.
	if (bStrikesAtAFixedPoint)
	{
		return FixedStrikePoint;
	}

	const FVector Origin = CastOrigin();
	AActor* Self = Avatar();
	const float ReachCm = CastOnAimedEnemyCm();
	if (!Self || bFreeRepeatHasOrigin || ReachCm <= 0.0f)
	{
		return Origin;
	}

	// THE ENEMY NEAREST WHERE THE PLAYER IS POINTING, WITHIN THE REACH OF THE PLAYER: Subjugate's and Exhume's rule
	// (`UCataclysmSummonSkill::StrikeAsItRises`), ruled Q6 of batch 7 (2026-12-13).
	TArray<AActor*> InReach = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Origin, ReachCm);
	if (InReach.IsEmpty())
	{
		// "WITH NO ENEMY WITHIN 20 M, IT STRIKES ROUND THE PLAYER": ruled Q5 of batch 7, so the ultimate is not wasted.
		return Origin;
	}
	const FVector Aim = AimPoint();
	InReach.Sort([&Aim](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Aim) < FVector::DistSquared(B.GetActorLocation(), Aim);
	});
	bCentredOnAnEnemy = true;
	LastEnemyCastOn = InReach[0];
	return InReach[0]->GetActorLocation();
}

void UCataclysmStrikeSkill::ShowTheStrikeToCome()
{
	const AActor* const Self = Avatar();
	// NOT FOR A WEAPON DRIVEN INTO THE GROUND, which strikes nothing.
	if (!Self || Params.bDisarmsUntilRecalled || !DrawsItsOwnEffects()
		|| !FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Cast))
	{
		return;
	}
	// WHERE THE SWING WOULD BE MADE NOW. It is asked again at the blow, which writes both of these itself.
	FVector Apex;
	{
		TGuardValue<bool> Centred(bCentredOnAnEnemy, bCentredOnAnEnemy);
		TGuardValue<TWeakObjectPtr<AActor>> On(LastEnemyCastOn, LastEnemyCastOn);
		Apex = SwingApex();
	}
	// THE MIDDLE OF WHAT IT STRIKES: half way along its line or before the user, and round where it is made for a strike on every side.
	const float ReachCm = SwingReachCm();
	const float LengthCm = Params.StrikeLineCm > 0.0f ? Params.StrikeLineCm : ArcDegrees() >= 360.0f ? 0.0f : ReachCm;
	const FVector Aim = AimDirection().GetSafeNormal2D();
	FCataclysmVisualPlace Place;
	Place.At = Apex + Aim * LengthCm * 0.5;
	Place.Toward = Apex + Aim * FMath::Max(LengthCm, ReachCm);
	Place.RadiusCm = ReachCm;
	Place.bFromADevice = CastingDevice() != nullptr;
	Place.Seconds = SecondsUntilTheSwingConnects();
	FCataclysmSkillVisuals::EndLasting(StrikeToCome);
	if (Place.Seconds > 0.0f)
	{
		StrikeToCome = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Cast, Place);
	}
	else
	{
		// A TRAP'S OR A GADGET'S FALLS NOW, so it is shown once and goes by itself.
		FCataclysmSkillVisuals::Play(Self, LooksAs(), ECataclysmVisualMoment::Cast, TypeItsEffectsAreDrawnAs(), Place);
	}
}

void UCataclysmStrikeSkill::ThrowTheBlow(float DamagePercent)
{
	AActor* Self = Avatar();
	const float ReachCm = ThrownReachCm();
	if (!Self || ReachCm <= 0.0f)
	{
		return;
	}

	// THE FIGURE THE SWING WOULD HAVE STRUCK FOR: the caller's when it gave one, otherwise the strike's own scaled
	// figure as `HitScaled` prices it with nothing consumed (a throw consumes nothing).
	const bool bScales = !Params.ScalingSource.IsEmpty()
		&& (Params.IncreasedDamagePer > 0.0f || Params.MoreDamagePer > 0.0f);
	const float Percent = DamagePercent >= 0.0f
		? DamagePercent
		: ScaledDamagePercent(bScales ? ScalingUnits(0, false) : 0.0f);

	// FROM WHERE THE USE IS CAST, ALONG ITS AIM, FLAT, as far as the row says. The cast origin is the caster's own
	// place unless a gadget's copy cast it (ruled 2026-10-14, `CastOrigin`).
	const FVector From = CastOrigin();
	const FVector To = From + AimDirection().GetSafeNormal2D() * ReachCm;

	// THE SHIELD THE HAND DRAWS, through the table and lookup the buried weapon uses. Null without the art, and then
	// the projectile's own effect is all that is drawn, which `SetBodyMesh` treats as normal.
	float MeshScale = 1.0f;
	const FName Base = UCataclysmBuriedWeapon::WeaponBaseFor(SkillTags);
	UStaticMesh* Mesh = Base.IsNone()
		? nullptr
		: UCataclysmWeaponMeshes::MeshFor(UCataclysmWeaponMeshes::LoadTable(), Base, MeshScale);

	// NOT PIERCING AND NOT RETURNING: the sentence gives the shield no way back, and a return strikes again everything
	// it passes (`BeginReturn`). Ruled 2026-12-09. THIS SKILL IS THE FIRING SKILL, so every enemy it touches is priced
	// as the bash and held as the bash holds (`LayWhatALandedShotCarries`): the stun on every ricochet is the bash's own.
	// UNLESS A ROW SAYS IT COMES BACK (Gravebell's skill enchantment, DTH-GS-H-2, 2026-12-14): then it passes through
	// every enemy it meets and returns to the thrower, striking again on the way back. See `StrikeThrownReturnsStat`.
	const bool bReturns = ThrownReturns();
	ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
		Self, From, To, ThrownRadiusCm, ThrownSpeedCmPerSecond, /*InPierce=*/bReturns ? ThrownReturnsPierce : 0,
		/*bInReturns=*/bReturns, Percent, SkillTags, /*bInBurns=*/false, Mesh, /*InFlightSeconds=*/0.0f,
		CritChancePercent, LastHealthCostPercentOfMaximum, /*InFiringSkill=*/this);
	LastThrown = Shot;
	if (!Shot)
	{
		return;
	}
	Shot->bStrikesFromAPoint = StartsElsewhere();
	Shot->StrikesFromPoint = From;
	Shot->CastBy = FreeRepeatCastBy;
	Shot->StartedFrom = StartsFrom.Body;
	FCataclysmSkillVisuals::BeginFlight(Self, *Shot, LooksAs(), TypeItsEffectsAreDrawnAs(), Shot->BodyRadiusCm, CastingDevice() != nullptr);

	// AND A THROW THAT COMES BACK SETS OFF THE THROWER'S MINIONS ON ITS PATH AND ORDERS THE COMMAND STRIKE WHEN IT IS
	// BACK, as the swing it replaces does in its arc (DTH-GS-H-2). See `FinishTheReturningThrow`.
	if (bReturns)
	{
		Shot->OnFinished.AddUObject(this, &UCataclysmStrikeSkill::FinishTheReturningThrow);
	}

	// IT STRIKES WHAT IT TOUCHES AND GOES OFF IN NO RADIUS. A shot that does not pierce otherwise stops at its first
	// enemy and strikes everything within its width there, and a bash states one target.
	Shot->bDetonatesWhenItStops = false;

	// AND IT RICOCHETS AS MANY TIMES AS `projectile_bounces` ASKED WITH THIS SKILL'S TAGS SAYS, each time to the
	// nearest enemy it has not struck within the row's reach, adding nothing per ricochet: the sentence adds none.
	// Carom's rule, no blast where it stops.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const int32 Ricochets = Mine
		? FMath::Max(0, FMath::RoundToInt(Mine->StatForSkill(
			FName(UCataclysmProjectileSkill::ProjectileBouncesStat), SkillTags, 0.0f)))
		: 0;
	if (Ricochets > 0)
	{
		Shot->GlancesOnward(Ricochets, ReachCm, /*InDamagePercentPer=*/0.0f, /*bInKeepsItsBlast=*/false);
	}

	// AND A WEAPON A ROW LODGES STAYS IN THE WOUND, AND THIS SKILL WAITS FOR IT: DTH-DAG-H-6, ruled 2026-12-12 (b). FROM
	// THE THROW, so a throw that strikes nothing still waits ("cannot be used again until it returns"), and ONLY THE
	// PLAYER'S OWN USE: a free repeat (Gravepoint's "strikes twice", DTH-DAG-H-7, a gadget's copy) throws without
	// lodging, and `CanActivateAbility` does not refuse it. A judgement of the building session, so the two rows combine
	// (the owner's rule of 2026-12-05, "When possible, they should combine").
	// AND A WEAPON A ROW DROPS LIES WHERE THE THROW FINISHED, TO BE WALKED OVER: WAR-AXE-H-7, accepted 2026-12-13. Only
	// the player's own use, as the lodging below: a free repeat throws a copy and keeps the hands full.
	if (!bFreeRepeat && ThrownDropsTheWeapon())
	{
		Shot->OnFinished.AddUObject(this, &UCataclysmStrikeSkill::DropWhereItStopped);
	}

	const float LodgeSeconds = bFreeRepeat ? 0.0f : ThrownLodgesSeconds();
	if (LodgeSeconds > 0.0f && GetWorld())
	{
		LodgedUntilSeconds = GetWorld()->GetTimeSeconds() + LodgeSeconds;
		LodgedForSeconds = LodgeSeconds;
		Shot->OnFinished.AddUObject(this, &UCataclysmStrikeSkill::LodgeWhereItStopped);
	}
}

const TCHAR* UCataclysmStrikeSkill::StrikeThrownLodgesSecondsStat = TEXT("strike_thrown_lodges_seconds");

float UCataclysmStrikeSkill::ThrownLodgesSeconds() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `ThrownReachCm` is: the row names Gravepoint's tag set, so it reaches that
	// skill and no other.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(StrikeThrownLodgesSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

float UCataclysmStrikeSkill::LodgedSecondsLeft() const
{
	const UWorld* World = GetWorld();
	if (!World || LodgedUntilSeconds <= 0.0)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(LodgedUntilSeconds - World->GetTimeSeconds()));
}

const TCHAR* UCataclysmStrikeSkill::StrikeThrownDropsTheWeaponStat = TEXT("strike_thrown_drops_the_weapon");

bool UCataclysmStrikeSkill::ThrownDropsTheWeapon() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `ThrownReachCm` is: the row names Cleaving Blow's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(StrikeThrownDropsTheWeaponStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmStrikeSkill::FinishTheReturningThrow(ACataclysmProjectile* Shot)
{
	if (!Shot)
	{
		return;
	}

	// THE THROWER'S MINIONS ON THE PATH IT FLEW GO OFF, ALONG THE WHOLE FLIGHT, AS WIDE AS THE THROWN WEAPON: Marrow
	// Lance's rule (`UCataclysmProjectileSkill::FinishOneShot`), whose line is known only when it finishes. Out and back,
	// corners and all (issue #3250).
	DetonateOwnMinionsAlongPath(Shot->PathFlown(), ThrownRadiusCm, Shot->StartedFrom.Get());

	// AND EVERYTHING ELSE THE THROWER COMMANDS STRIKES THE FIRST ENEMY THE WEAPON LANDED ON GOING OUT, the row's command
	// strike (Q1, ruled 2026-12-14), after the minions have gone off, as the swing orders it. Not onto a dead enemy.
	if (Params.bCommandStrike)
	{
		AActor* First = Shot->FirstLandedOn.Get();
		if (IsValid(First) && !UCataclysmSkillEffects::IsDead(First))
		{
			OrderEveryCommandedStrikeOn(First);
		}
	}
}

void UCataclysmStrikeSkill::DropWhereItStopped(ACataclysmProjectile* Shot)
{
	AActor* Self = Avatar();
	if (!Shot || !IsValid(Self) || UCataclysmSkillEffects::IsDead(Self) || ACataclysmPlantedWeapon::HeldBy(Self))
	{
		// A DEAD THROWER KEEPS THE AXE, because a death hands a dropped weapon back (`MarkDead`); and ONE WEAPON IN THE
		// GROUND AT A TIME, as `Plant` itself refuses a second.
		return;
	}

	// WHERE IT LIES: beside the last enemy it struck, half a metre out from the body on the side the throw came from,
	// or where the flight stopped when it struck nobody. Either is on the throw's own path, which the axe has just
	// flown through, so it is open floor; that is why no walkable spot is searched for, a change from the proposal's
	// wording and a judgement of the building session. AT THE THROWER'S FEET'S HEIGHT, the floor the fight is on.
	const FVector CameFrom = Shot->StartedAt;
	FVector Where = Shot->GetActorLocation();
	if (const AActor* Struck = Shot->LastEnemyTouched(); IsValid(Struck))
	{
		FVector Toward = CameFrom - Struck->GetActorLocation();
		Toward.Z = 0.0f;
		if (!Toward.Normalize())
		{
			Toward = -Struck->GetActorForwardVector();
		}
		float BodyRadius = 0.0f;
		float BodyHalfHeight = 0.0f;
		Struck->GetSimpleCollisionCylinder(BodyRadius, BodyHalfHeight);
		Where = Struck->GetActorLocation() + Toward * (BodyRadius + DroppedBesideCm);
	}
	float SelfRadius = 0.0f;
	float SelfHalfHeight = 0.0f;
	Self->GetSimpleCollisionCylinder(SelfRadius, SelfHalfHeight);
	Where.Z = Self->GetActorLocation().Z - SelfHalfHeight;

	// WHAT IS LYING THERE, ASKED OF THE CHARACTER, as Sundering Throw asks it. Recorded, not acted on.
	FString WeaponType;
	if (const UCataclysmWeaponSlotsComponent* Slots = Self->FindComponentByClass<UCataclysmWeaponSlotsComponent>())
	{
		WeaponType = Slots->GetEquippedWeaponType();
	}
	ACataclysmPlantedWeapon* Axe = ACataclysmPlantedWeapon::Plant(Self, Where, WeaponType, /*InFire=*/nullptr,
																  /*InMorePerSecond=*/0.0f);
	if (!Axe)
	{
		return;
	}
	Axe->WaitToBeFetched();
	Axe->DrawLying(SkillTags, CameFrom);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' was thrown and dropped at %s; %s fights unarmed until they walk over it."),
		   *SkillName, *Where.ToCompactString(), *GetNameSafe(Self));
}

void UCataclysmStrikeSkill::LodgeWhereItStopped(ACataclysmProjectile* Shot)
{
	AActor* Struck = Shot ? Shot->LastEnemyTouched() : nullptr;
	const float Left = LodgedSecondsLeft();
	if (!IsValid(Struck) || Left <= 0.0f)
	{
		return;
	}
	// IN THE SIDE IT CAME FROM: the thrower's side, as a buried axe is drawn in the side its throw came from.
	const AActor* Thrower = Shot->GetOwner();
	UCataclysmLodgedWeapon::LodgeIn(Struck, SkillTags, Thrower ? Thrower->GetActorLocation() : Shot->StartedAt, Left);
}

namespace CataclysmStrikeSkillReach
{
	/**
	 * Whether this use's strike reaches to an enemy's near edge rather than its centre: ONLY A STRIKE FROM THE PLAYER'S
	 * OWN BODY. The owner's ruling of 2026-12-09, "Count their body", told "only for your attacks; enemies' attacks
	 * unchanged", and the coordinating session's ruling the same day that it means a strike whose apex is the player
	 * character: a use given a free start elsewhere (`bFreeRepeatHasOrigin`) is not. So a trap's or a gadget's copy of
	 * the player's skill, a shadow image's, a Horde Ascendant follower's and the earthquake cast at a Fervour landing
	 * all measure to the centre, as they were sized; so do a minion, a thrall and a creature holding a player's build.
	 */
	bool StrikesFromThePlayersOwnBody(const AActor* Self, const UCataclysmSkillTemplate& Use)
	{
		return Self && Self->IsA<ACataclysmPlayerCharacter>() && !Use.bFreeRepeatHasOrigin;
	}
}

int32 UCataclysmStrikeSkill::SwingOnce(float DamagePercent)
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	// A STRIKE A ROW THROWS IS THROWN, EVERY SWING OF IT: the first, a spin's repeats, a held release and a closing
	// hit, so a row that adds swings adds throws. WAR-SHD-H-1, ruled 2026-12-09. Nothing below runs for it: the cone,
	// the curse loop and the arc are the swing's, and the thrown object strikes and curses what it touches itself.
	if (ThrownReachCm() > 0.0f)
	{
		ThrowTheBlow(DamagePercent);
		++SwingsMade;
		return 0;
	}

	// AND A SWING A ROW ROLLS OUT AS A RING STRIKES NOTHING NOW: its ring strikes each enemy as its edge arrives
	// (Requiem's skill enchantment, DTH-WND-U-2, 2026-12-14). See `StrikeRollsOutAsARingStat`.
	if (!bStrikingForTheRing && RollsOutAsARing())
	{
		BeginTheRing();
		++SwingsMade;
		return 0;
	}

	// EACH SWING STARTS WITH NO BLOW LANDED FROM BEHIND AND NOBODY STRUCK, and moves nobody yet (Emberpierce's skill
	// enchantment, DEM-DAG-H-2, 2026-12-19). See `RearHitMovesBehindNextMetresStat`.
	bRearBlowLandedThisSwing = false;
	StruckThisSwing.Reset();
	MovedBehindLastSwing.Reset();
	// AND TURNED ONTO NOBODY, WITH NOBODY FOUND ON THE FLOOR (Sundering Arc's WAR-GAX-H-6 and Molten Crush's DEM-HAM-H-5,
	// 2026-12-21).
	StruckAlone.Reset();
	MoreToTheOneStruckAlonePercent = 0.0f;
	FoundDownThisSwing.Reset();
	CarriesNecrosisToTear.Reset();
	// AND AS WIDE AS THE GROUND IT IS ABOUT TO WIDEN (Dent, 2026-12-23).
	OwnGroundReachCm = OwnGroundWidensToCm(CastOrigin(), CastOrigin(), ScaledGroundRadiusCm());

	// THE ENEMY THIS USE WENT TO AT ITS PRESS IS WHAT THIS SWING IS AIMED AT, for the length of the swing (Searing Hook's
	// skill enchantment, DEM-FST-H-1, 2026-12-21): from beside it again if it has moved out of reach meanwhile. None once it
	// is dead or cannot be reached, and the swing is then made as it was aimed. A free repeat is aimed by its own point.
	AActor* const GoneTo = StandWithinReachOf(WentTo.Get()) ? WentTo.Get() : nullptr;
	const TGuardValue<TWeakObjectPtr<const AActor>> AimedAtIt(
		ClickedTarget, GoneTo ? TWeakObjectPtr<const AActor>(GoneTo) : ClickedTarget);
	const TGuardValue<FVector> AndSoIsARepeat(FreeRepeatAim, GoneTo ? GoneTo->GetActorLocation() : FreeRepeatAim);
	// AND IT STARTS FROM WHOEVER STANDS NEAREST TO THAT ENEMY, the player beside it or a minion of theirs (Gathering Dark,
	// 2026-12-21). The start chosen at the press was the one nearest the cursor, which may be far from it.
	if (GoneTo)
	{
		ChooseWhereItStarts(/*NamedByARow=*/nullptr, /*bAimedAnew=*/true);
	}

	// Aimed at the cursor rather than at wherever the character happens to be
	// facing. A top-down game gives the player no other way to point a cone.
	//
	// AND AS WIDE AS `ArcDegrees` SAYS, which is the row's angle unless a melee
	// swing's caster holds Every Swing Lands. The nearest are still taken first
	// and the target limit still holds, so a one-target basic attack takes the
	// nearest enemy in any direction rather than only in front.
	//
	// UNLESS A ROW ROLLED THAT THIS USE HITS EVERY ENEMY NEARBY. Ruled 2026-10-06. Then it is every enemy within
	// that distance of the user, or within the skill's own reach when that is further, in every direction and with
	// no limit on how many.
	//
	// AND A STRIKE A ROW GIVES A LEAST ARC HAS NO TARGET LIMIT. Ruled
	// 2026-10-07: "hits ALL enemies in a 180 degree arc". Nought is how
	// `FindEnemiesInCone` is told there is no limit.
	//
	// THE APEX IS WHERE THE USE IS CAST FROM, the caster's own place unless a free start was given another: a
	// gadget's copy swings from the gadget. Ruled 2026-10-14; see `CastOrigin`.
	//
	// A SWING FROM THE PLAYER'S OWN BODY REACHES TO AN ENEMY'S NEAR EDGE, every other to its centre. The owner's ruling
	// of 2026-12-09, reversing P7-c for the player: "Count their body", "only for your attacks; enemies' attacks
	// unchanged". See `CataclysmStrikeSkillReach::StrikesFromThePlayersOwnBody` for what is not the player's own body.
	//
	// AND A STRIKE A ROW GIVES A LINE ALSO STRIKES EVERY ENEMY IN THAT LINE, with no target limit on the cone either:
	// "a 6 meter thrust through every enemy in its line" (WAR-SW-H-1, accepted 2026-12-11). The line is ADDED to the
	// cone, not put in its place, so a row widening the arc and a row giving a line both happen (the owner's rule of
	// 2026-12-05, "When possible, they should combine"). An enemy in both is struck once. Allies and a deployable's
	// wearer are still found in the cone alone: no line row reaches a point-blank or deployable strike.
	const float LineCm = LineReachCm();
	const int32 MostTargets = ArcAtLeastDegrees() > 0.0f || LineCm > 0.0f ? 0 : Params.MaxTargets;
	// A CAST OF A GADGET'S VOLLEY LOOKS FOR EVERYBODY IN THE CONE, and its limit is given below to those it may still strike
	// (`LeaveOutWhomAnotherCastStruck`, 2026-12-21): a one-target strike would else find the nearest again each time.
	const bool bOfAVolley = IsACastOfAVolley();
	//
	// AND A STRIKE A ROW CASTS ON THE AIMED ENEMY IS CENTRED ON THAT ENEMY (DTH-DAG-U-1, `SwingApex`), and then reaches
	// to each enemy's centre: it is not swung from the player's own body.
	//
	// AND A SWING A ROW HAS DEALT BY THE PLAYER'S NEAREST MINION IS STRUCK FROM WHERE THAT MINION STANDS, AT THAT
	// MINION'S TARGET ALONE (Mercy Stroke's skill enchantment, DTH-SW-H-3, 2026-12-14). See
	// `StrikeDealtByMinionMetresStat`. With no minion in reach, or one with no target, the player swings as usual.
	AActor* DealingMinion = nullptr;
	AActor* MinionsTarget = nullptr;
	const bool bDealtByMinion = FindTheMinionThatDealsIt(DealingMinion, MinionsTarget);
	LastDealtBy = DealingMinion;
	// AND THAT MINION IS WHERE THE USE STARTS, so its push, its "from behind" and the ground it leaves are measured from
	// there, and it is not detonated (2026-12-21). See `StartsFrom`.
	if (bDealtByMinion)
	{
		StartFrom(DealingMinion);
	}
	FVector Apex = bDealtByMinion ? DealingMinion->GetActorLocation() : SwingApex();
	// AND A STORM'S LASH IS NOT SWUNG FROM THE PLAYER'S BODY EITHER (WAR-WHP-U-6): it reaches each enemy's centre.
	// BUT A LATER BLOW OF A USE REACHES AS ITS FIRST BLOW DID (Fault, 2026-12-21), or an enemy standing at the edge of the
	// first would be missed by "the same blow" where it had not moved.
	const bool bToTheBodyEdge = bLaterBlowOfAUse
		? FirstBlowsFigures.bReachesToTheBodyEdge
		: !bCentredOnAnEnemy && !bLeftAsAStormThisUse
			&& CataclysmStrikeSkillReach::StrikesFromThePlayersOwnBody(Self, *this);
	// HEAVIEST BODY OF THE SINGULARITY'S TREE (2026-12-22): a strike all round that pulls before it strikes pulls to the
	// strongest first and is then made round that enemy. NOT ONE THAT TAKES ONE ENEMY, which is no area.
	bPulledFirst = false;
	if (!bDealtByMinion && Params.MaxTargets != 1 && ArcDegrees() >= 360.0f && PullsBeforeItStrikes())
	{
		if (const TOptional<FVector> There = PullToTheStrongestFirst(
				Apex, UCataclysmTargeting::FindEnemiesInCone(GetWorld(), Self, Apex, AimDirection(), SwingReachCm(),
															 ArcDegrees(), /*MaxTargets=*/0, bToTheBodyEdge)))
		{
			Apex = There.GetValue();
		}
	}
	// AND WHOEVER COLLAPSING STAR OR BLACK STAR PULLS FIRST, before it is asked who is struck. A SWEEP THAT HEAVIEST BODY PUTS ON
	// AN ENEMY GOES ALL ROUND IT: "a sweep in front becomes a strike all around that enemy" (the owner's page).
	float SweptDegrees = ArcDegrees();
	if (!bDealtByMinion && GathersFirst())
	{
		FCataclysmStrikeReach Reach;
		Reach.Centre = Apex;
		Reach.ReachCm = SwingReachCm();
		Reach.Facing = AimDirection();
		Reach.Degrees = SweptDegrees;
		Reach.bToTheBodyEdge = bToTheBodyEdge;
		const FVector There = GatherBeforeTheStrike(Reach);
		SweptDegrees = There.Equals(Apex) ? SweptDegrees : 360.0f;
		Apex = There;
	}
	LastSwingApex = Apex;
	bLastSwingReachedTheBodyEdge = bToTheBodyEdge;
	// A DEVICE'S COPY OF AN ULTIMATE THAT MOVES ITS USER (`ACataclysmMinion::AsADeviceCasts`, 2026-12-23): a charge's copy
	// strikes the line it would have run, and a flicker's strikes one enemy a swing, each in turn, out of all in reach.
	const bool bAlongALine = Params.StrikeLineCm > 0.0f;
	const FVector LinesEnd = Apex + AimDirection() * Params.StrikeLineCm;
	const bool bOneInTurn = Params.bStrikesOneInTurn;
	TArray<AActor*> Targets = ThisUseHitsAllWithinCm > 0.0f
		? UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, Apex, FMath::Max(ThisUseHitsAllWithinCm, SwingReachCm()))
		: bAlongALine
		? UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Self, Apex, LinesEnd, SwingReachCm())
		: UCataclysmTargeting::FindEnemiesInCone(
			GetWorld(), Self, Apex, AimDirection(),
			SwingReachCm(), SweptDegrees, bOfAVolley || bOneInTurn ? 0 : MostTargets, bToTheBodyEdge);
	// WITH NOBODY THAT NEAR, THE NEAREST ENEMY AS FAR AS A ROW DRAGS ITS ONE TARGET FROM (Swallow, 2026-12-23): one enemy, and
	// no more than one where another row takes the strike's limit away. See `StrikeDragsItsTargetFromMetresStat`.
	if (const float FarCm = DragsItsTargetFromCm(); FarCm > SwingReachCm() && Targets.IsEmpty() && !bDealtByMinion)
	{
		Targets = UCataclysmTargeting::FindEnemiesInCone(GetWorld(), Self, Apex, AimDirection(), FarCm, SweptDegrees,
														 /*MaxTargets=*/bOfAVolley ? 0 : 1, bToTheBodyEdge);
	}
	LeaveOutWhomAnotherCastStruck(Targets, ThisUseHitsAllWithinCm > 0.0f || bOneInTurn ? 0 : MostTargets);
	if (bOneInTurn)
	{
		AActor* const Next = WhoseTurnItIs(Targets, Apex);
		Targets.Reset();
		if (Next)
		{
			++TimesStruckInTurn.FindOrAdd(Next);
			Targets.Add(Next);
		}
	}
	if (LineCm > 0.0f)
	{
		const int32 InTheCone = Targets.Num();
		for (AActor* InTheLine : EnemiesInLine(GetWorld(), Self, Apex, AimDirection(), LineCm,
												LineWidthCm * 0.5f * AreaOfEffectMultiplier()))
		{
			Targets.AddUnique(InTheLine);
		}
		// STILL NEAREST FIRST, as each search returns them, when the line added anyone.
		if (Targets.Num() > InTheCone)
		{
			Targets.Sort([&Apex](const AActor& A, const AActor& B)
			{
				return FVector::DistSquared(A.GetActorLocation(), Apex)
					 < FVector::DistSquared(B.GetActorLocation(), Apex);
			});
		}
	}

	// AND A STRIKE A ROW GIVES A REAR REACH ALSO STRIKES EVERY ENEMY THAT CLOSE AT ITS BACK, for a share of the swing's
	// blow: "also drives the spear's butt behind you, striking every enemy within 2 meters at your back for 50% of the
	// sweep's damage" (DTH-SPR-H-7, accepted 2026-12-12). The half circle behind the aim, from the same apex, with no
	// target limit. An enemy the swing's own area already holds is not among them: it is struck once, by the swing.
	// Nobody is searched for by a user without both rows, nor by a use that hits every enemy nearby.
	// A STRIKE THAT RAISES A RING OF WALL STRIKES WHAT STANDS ON THE RING, INSTEAD OF ITS CONE (Upthrust's ring,
	// DEM-HAM-S-2, ruled 2026-12-13): every enemy from `WallRingBandCm` inside the ring to as far outside it (Q10), round
	// where the ring rises, and none inside it (Q12). Its cone is the line the ring replaces.
	const float RingCm = WallRingCm();
	if (RingCm > 0.0f)
	{
		const FVector RingMiddle = CastOrigin();
		Targets = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, RingMiddle, RingCm + WallRingBandCm);
		Targets.RemoveAll([&RingMiddle, RingCm](const AActor* Enemy)
		{
			return FVector::Dist2D(Enemy->GetActorLocation(), RingMiddle) < RingCm - WallRingBandCm;
		});
	}

	// AND A FINAL HIT A ROW REACHES FURTHER WITH ALSO STRIKES EACH ENEMY THE SPIN STRUCK, still alive and within the
	// row's metres of where it strikes from, once each (WAR-GAX-U-5, 2026-12-19). See `StrikeFinalHitReachesStruckMetresStat`.
	if (bSwingingTheFinalHit)
	{
		const float StruckReachCm = FinalHitReachesStruckCm();
		if (StruckReachCm > 0.0f)
		{
			for (const TWeakObjectPtr<AActor>& Recorded : StruckThisSpin)
			{
				AActor* Enemy = Recorded.Get();
				if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && !AtNoHealth(Enemy)
					&& !Targets.Contains(Enemy)
					&& FVector::Dist(Enemy->GetActorLocation(), Apex) <= StruckReachCm)
				{
					Targets.Add(Enemy);
					++FinalHitReachedBeyondItsReach;
				}
			}
		}
	}

	// THE MINION'S TARGET, AND NOTHING ELSE, when a minion deals this swing: "at that minion's target".
	if (bDealtByMinion)
	{
		Targets.Reset();
		Targets.Add(MinionsTarget);
		UE_LOG(LogCataclysm, Log, TEXT("'%s' is dealt by %s at %s."), *SkillName, *GetNameSafe(DealingMinion),
			   *GetNameSafe(MinionsTarget));
	}

	// AND NOBODY ANOTHER CAST OF ITS VOLLEY STRUCK, among those the parts above added (2026-12-21): before the hauls, and
	// before the fires go out, so an enemy this cast may not strike keeps its fire.
	LeaveOutWhomAnotherCastStruck(Targets);

	// AND THE ENEMY THIS USE WENT TO IS STRUCK FIRST, whoever else stands as near, so a strike at one enemy strikes that one
	// (DEM-FST-H-1, 2026-12-21). A use that hits every enemy nearby strikes them all as well.
	if (GoneTo)
	{
		Targets.Remove(GoneTo);
		Targets.Insert(GoneTo, 0);
		if (MostTargets > 0 && ThisUseHitsAllWithinCm <= 0.0f && Targets.Num() > MostTargets)
		{
			Targets.SetNum(MostTargets);
		}
	}

	// AND A SWING WITH A HEAVILY ARMOURED ENEMY IN IT STRIKES THAT ONE ALONE, WHEN A ROW SAYS SO, for more damage for each of
	// the others (Sundering Arc's skill enchantment, WAR-GAX-H-6, 2026-12-21; `StrikeOntoOneArmouredPercentPerOtherStat`).
	// Once everybody the swing would strike is known, and before anything is done to them. The nearest such enemy: the
	// list is nearest first.
	if (const float PerOther = OntoOneArmouredPercentPerOther(); PerOther > 0.0f)
	{
		AActor* const* const Armoured = Targets.FindByPredicate(
			[](const AActor* Enemy) { return UCataclysmEnemyStrength::IsHeavilyArmoured(Enemy); });
		if (Armoured)
		{
			AActor* const TheOne = *Armoured;
			MoreToTheOneStruckAlonePercent = PerOther * static_cast<float>(Targets.Num() - 1);
			StruckAlone = TheOne;
			Targets.Reset();
			Targets.Add(TheOne);
		}
	}

	// AND A SWING A ROW HAULS ONE AT A TIME STRIKES NOBODY NOW: each enemy it caught is struck in turn, nearest first,
	// over the row's seconds (Last Toll's skill enchantment, DTH-WHP-U-4, 2026-12-19). See
	// `StrikeHaulsOneAtATimeSecondsStat`. A swing that caught nobody swings as usual.
	if (!bStrikingForTheHauls && !bDealtByMinion && !Targets.IsEmpty() && HaulsOneAtATimeSeconds() > 0.0f)
	{
		BeginTheHauls(Targets);
		if (bHauling)
		{
			++SwingsMade;
			return 0;
		}
	}

	// AND THE TWO DRAGS OF THE VOID'S FIST (2026-12-23), once it is known whom the swing strikes and before it strikes them.
	// SWALLOW'S FIRST: its one enemy is brought to where the use is cast from, and struck wherever that leaves it.
	// NOT A BOSS, which is struck where it stands (the approved page).
	const ACataclysmEnemyCharacter* const Brought =
		Targets.IsEmpty() ? nullptr : Cast<const ACataclysmEnemyCharacter>(Targets[0]);
	if (DragsItsTargetFromCm() > 0.0f && !Targets.IsEmpty() && IsValid(Targets[0]) && !(Brought && Brought->IsBoss()))
	{
		FCataclysmPullRules Rules = PullRules();
		Rules.bStaysAPull = true;
		PullAndShowIt(Self, Targets[0], CastOrigin(), /*DistanceCm=*/0.0f, Rules);
	}
	// AND BECKON'S: every splintered enemy that the blow does not strike comes closer.
	if (const float SplinteredCm = AreaFromWornRowsCm(StrikeDragsTheSplinteredWithinMetresStat); SplinteredCm > 0.0f)
	{
		const FGameplayTag Splinter = UCataclysmDebuffs::VoidSplinterTag();
		DragToward(CastOrigin(), SplinteredCm, FromWornRows(StrikeDragsTheSplinteredMetresStat) * 100.0f,
				   /*bBeforeTheStrike=*/false, [&Targets, &Splinter](const AActor* Each)
		{
			// ASKED AS THE CONDITION `target_carries_void_splinter` ASKS IT.
			return Targets.Contains(Each) || !Splinter.IsValid() || !UCataclysmDebuffs::TagsOnActor(Each).HasTag(Splinter);
		});
	}

	// OR THE SWING'S OWN REACH AND ARC TURNED ROUND, for a row that cracks it behind its user as well (Searing Lash's skill
	// enchantment, DEM-WHP-H-5, 2026-12-21): see `StrikeCracksBackPercentStat`.
	const float CracksBack = CracksBackPercent();
	const float RearCm = CracksBack > 0.0f ? SwingReachCm() : RearReachCm();
	const float RearArc = CracksBack > 0.0f ? ArcDegrees() : RearArcDegrees;
	const float RearPercent = CracksBack > 0.0f ? CracksBack : RearDamagePercent();
	TArray<AActor*> Rear;
	if (RearCm > 0.0f && RearPercent > 0.0f && ThisUseHitsAllWithinCm <= 0.0f)
	{
		for (AActor* Behind : UCataclysmTargeting::FindEnemiesInCone(
				GetWorld(), Self, Apex, -AimDirection(), RearCm, RearArc, /*MaxTargets=*/0, bToTheBodyEdge))
		{
			if (!Targets.Contains(Behind))
			{
				Rear.Add(Behind);
			}
		}
		LeaveOutWhomAnotherCastStruck(Rear);
	}

	// AND IT IS SWUNG FROM EACH PATCH OF ITS OWN GROUND NEAR THE USER, WHEN A ROW SAYS SO (Molten Cleave's skill enchantment,
	// DEM-GAX-H-6, 2026-12-21; `StrikeFromOwnGroundMetresStat`): the same reach and arc, the way the user points, from the
	// middle of each. Whoever neither the swing nor its back holds is struck once, however many patches reach it. TO EACH
	// ENEMY'S CENTRE: only a swing from the player's own body reaches to a near edge (the owner, 2026-12-09).
	const float FromGroundPercent = StrikesFromOwnGroundPercent();
	const TArray<FVector> OwnGround = FromGroundPercent > 0.0f ? MiddlesOfOwnGroundNear(Apex) : TArray<FVector>();
	TArray<AActor*> FromGround;
	for (const FVector& Middle : OwnGround)
	{
		for (AActor* Near : UCataclysmTargeting::FindEnemiesInCone(
				GetWorld(), Self, Middle, AimDirection(), SwingReachCm(), ArcDegrees(), /*MaxTargets=*/0,
				/*bToTheBodyEdge=*/false))
		{
			if (!Targets.Contains(Near) && !Rear.Contains(Near))
			{
				FromGround.AddUnique(Near);
			}
		}
	}
	LeaveOutWhomAnotherCastStruck(FromGround);

	// AND EVERY ALLY INSIDE THE SAME AREA, WHEN A ROW STRIKES ALLIES WITH THIS SKILL. Ruled 2026-10-15, for "Your AOE
	// skills deal 50%-75% of their damage to nearby allies as well as enemies" (R2, R3): the same sphere or cone, on the
	// friendly side, the user left out, and with no limit on how many, a judgement of the writing session. Nobody is
	// searched for by a user without the row.
	const TArray<AActor*> Allies = AreaShareOnAlliesPercent() <= 0.0f
		? TArray<AActor*>()
		: ThisUseHitsAllWithinCm > 0.0f
		? UCataclysmAreaShareOnAllies::AlliesInSphere(
			GetWorld(), Self, Apex, FMath::Max(ThisUseHitsAllWithinCm, SwingReachCm()))
		: bAlongALine
		? UCataclysmAreaShareOnAllies::AlliesInLine(GetWorld(), Self, Apex, LinesEnd, SwingReachCm())
		: UCataclysmAreaShareOnAllies::AlliesInCone(
			GetWorld(), Self, Apex, AimDirection(), SwingReachCm(), ArcDegrees());

	// AND THE USER ITSELF, WHEN ITS DEPLOYABLE CAST THIS SWING AS AN AREA STRIKE AND IT STANDS INSIDE. Ruled 2026-10-19
	// (B2, B5), for "Your deployables and traps deal full damage to you if you are within their blast radius": the same
	// sphere or cone, measured from the deployable's place. A STRIKE LIMITED TO ONE TARGET IS A SINGLE-TARGET BLOW AND
	// STRIKES NOBODY HERE, a judgement of the writing session: the basic attack's swing is one. Null for a user without
	// the row and for every use no deployable cast. AND A SKILL TRAP ALREADY USED UP IS FOUND BY THE USE'S IDENTITY OF
	// IT (traps layer 7, L-1, ruled 2026-10-22), for a swing a row's cast delay holds back until the trap is gone.
	AActor* WearerOnTheLine = nullptr;
	if (bAlongALine)
	{
		WearerOnTheLine = UCataclysmDeployableSelfBlast::WearerInSphere(
			GetWorld(), Self, FreeRepeatCastBy.Get(), Apex, Params.StrikeLineCm + SwingReachCm(), FreeRepeatCastBy);
		if (WearerOnTheLine
			&& !UCataclysmTargeting::IsInLine(Apex, LinesEnd, WearerOnTheLine->GetActorLocation(), SwingReachCm()))
		{
			WearerOnTheLine = nullptr;
		}
	}
	AActor* const StruckWearer = ThisUseHitsAllWithinCm <= 0.0f && MostTargets == 1
		? nullptr
		: ThisUseHitsAllWithinCm > 0.0f
		? UCataclysmDeployableSelfBlast::WearerInSphere(
			GetWorld(), Self, FreeRepeatCastBy.Get(), Apex, FMath::Max(ThisUseHitsAllWithinCm, SwingReachCm()),
			FreeRepeatCastBy)
		: bAlongALine
		? WearerOnTheLine
		: UCataclysmDeployableSelfBlast::WearerInCone(
			GetWorld(), Self, FreeRepeatCastBy.Get(), Apex, AimDirection(), SwingReachCm(), ArcDegrees(),
			FreeRepeatCastBy);

	// THE FIRES GO OUT BEFORE THE BLOW LANDS, and that order is required rather
	// than tidy. Quench gives an enemy whose fire was just put out 50% more
	// damage and Extinction's damage rises with how many went out at once, so
	// the blow cannot be sized until this has run. Inert for every skill that
	// does not state `ConsumeBurn`, which is 51 of the 56 Demonic rows.
	const TArray<AActor*> Consumed = ConsumeBurnFrom(Targets);

	// AND FOR TOUCH OFF THE BLOWS ARE ITS BURSTS, NOT ITS AREA. Ruled 2026-12-19 by the coordinating session, the literal
	// design: "Touch off every burning enemy within 8 meters at once. Each one's fire is consumed for a burst of damage
	// in a 3 meter radius around them, and those bursts set alight anything they catch." The area found above chose
	// which burning enemies were touched off (`Consumed`) and strikes nothing itself. Each burst is the skill's hit, at
	// its own figure and with every rider, so its `Burn=1` sets alight what it catches; an enemy takes one burst a use
	// unless the skill can shotgun (`EnemiesTheBurstsStrike`). The allies' share and a deployable's wearer are looked for
	// inside the bursts rather than the area, and the swing's back strikes nothing: it is a share of a blow the area no
	// longer deals. See `BurstsAreItsHits`.
	const bool bBursts = BurstsAreItsHits();
	TArray<AActor*> BurstBlows;
	TArray<AActor*> BurstAllies;
	AActor* BurstWearer = nullptr;
	if (bBursts)
	{
		BurstBlows = EnemiesTheBurstsStrike(Consumed);
		LastBurstBlows = BurstBlows.Num();
		const float BurstCm = Params.ConsumeRadiusCm * AreaOfEffectMultiplier();
		for (const AActor* One : Consumed)
		{
			if (!IsValid(One))
			{
				continue;
			}
			if (AreaShareOnAlliesPercent() > 0.0f)
			{
				for (AActor* Ally : UCataclysmAreaShareOnAllies::AlliesInSphere(
						GetWorld(), Self, One->GetActorLocation(), BurstCm))
				{
					BurstAllies.AddUnique(Ally);
				}
			}
			if (!BurstWearer)
			{
				BurstWearer = UCataclysmDeployableSelfBlast::WearerInSphere(
					GetWorld(), Self, FreeRepeatCastBy.Get(), One->GetActorLocation(), BurstCm, FreeRepeatCastBy);
			}
		}
		// THE ENEMIES STRUCK, EACH ONCE, for the attack's count and for what the blows carry after them.
		Targets.Reset();
		for (AActor* Struck : BurstBlows)
		{
			Targets.AddUnique(Struck);
		}
		Rear.Reset();
	}
	const TArray<AActor*>& Blows = bBursts ? BurstBlows : Targets;
	const TArray<AActor*>& AlliesStruck = bBursts ? BurstAllies : Allies;
	AActor* const WearerStruck = bBursts ? BurstWearer : StruckWearer;

	// AND THE ENEMIES ALREADY PINNED AS THIS SWING STRIKES ARE NOTED, EACH WITH WHERE IT STANDS, WHEN A ROW TEARS THE WEAPON
	// OUT OF THEM (Impale's skill enchantment, DEM-SPR-H-4, 2026-12-21; `StrikeTearsOutOfPinnedPercentStat`). BEFORE THE
	// BLOW, which would lay its own pin and may kill one. Nobody is asked about by a user without the row.
	const float TearPercent = TearsOutOfPinnedPercent();
	TArray<TPair<AActor*, FVector>> AlreadyPinned;
	if (TearPercent > 0.0f)
	{
		for (AActor* Target : Targets)
		{
			if (IsValid(Target) && UCataclysmSkillEffects::IsPinned(Target))
			{
				AlreadyPinned.Emplace(Target, Target->GetActorLocation());
				FoundPinnedThisUse.AddUnique(Target);
			}
		}
	}

	// AND THE ENEMIES ON THE FLOOR AS THIS SWING STRIKES, WHEN A ROW DEALS THEM MORE AND KEEPS THEM THERE (Molten Crush's
	// skill enchantment, DEM-HAM-H-5, 2026-12-21; `StrikeMoreToTheDownedPercentStat`). BEFORE THE BLOW, which reads them.
	// Not one whose knockdown a strike has kept longer already: "once each time it is knocked down".
	const float KeptDownLongerSeconds = KeepsDownLongerSeconds();
	if (KeptDownLongerSeconds > 0.0f || MoreToTheDownedPercent() > 0.0f)
	{
		for (const AActor* Target : Targets)
		{
			if (UCataclysmSkillEffects::IsKnockedDownAndNotKeptLonger(Target))
			{
				FoundDownThisSwing.AddUnique(Target);
			}
		}
	}

	// AND WHETHER THE NEAREST ENEMY OF THE SWING CARRIES THE USER'S NECROSIS, AND WHERE IT STANDS, WHEN A ROW TEARS IT OUT
	// (Soul Lash's skill enchantment, DTH-WHP-H-7, 2026-12-21; `StrikeMovesNecrosisMetresStat`). BEFORE THE BLOW, which may
	// kill it.
	if (MovesNecrosisWithinCm() > 0.0f && !Targets.IsEmpty()
		&& UCataclysmDebuffs::CarriesNecrosisLaidBy(Targets[0], Self))
	{
		CarriesNecrosisToTear = Targets[0];
		CarriedNecrosisAt = Targets[0]->GetActorLocation();
	}

	// The knockback goes with it. It used to be applied here, for Strikes only;
	// issue #626 moved it into HitTargets so that every shape can shove, which
	// is what making it a rider means.
	//
	// AND THE BLOW IS SIZED BY WHAT THIS SKILL SCALES WITH. `HitScaled` is
	// `HitTargets` for a skill that scales with nothing, which is most of them.
	// A caller passing its own figure -- Pyroclasm's closing hit -- overrides
	// both, because that figure is already the skill's own final word.
	//
	// THE ARC IS SET ALIGHT AFTER BEING CONSUMED, WHICH IS WHAT THE ROWS SAY.
	// Quench: "the whole arc is set alight anew behind the blade". Extinction:
	// "anything still standing is set alight again". `HitTargets` applies the
	// burn, so consuming first and hitting second delivers both sentences in
	// the order they are written.
	//
	// AND THE ALLIES FOUND ABOVE ARE STRUCK FOR THEIR SHARE IN THE SAME ATTACK, after the enemies. Ruled 2026-10-15.
	// With none, these are `HitTargets` and `HitScaled` as they were.
	//
	// AND THE USER FOUND ABOVE IS STRUCK IN THE SAME ATTACK TOO, after them, for the percent an enemy that was not
	// consumed is struck for (B3). Ruled 2026-10-19. The attack is begun here only when the user is struck, so the
	// two calls below find it in progress and the user's blow is priced with the swing's count and what it bought.
	//
	// AND SO IS IT WHEN THE REAR IS STRUCK, so the enemies at the swing's back are counted with the swing's own and are
	// struck in the same attack, after them, for their share of the figure an unconsumed enemy is struck for. AND WHEN THE
	// SWINGS FROM ITS OWN GROUND STRIKE ANYBODY (DEM-GAX-H-6, 2026-12-21), after those, for theirs.
	const float UsersPercent = DamagePercent >= 0.0f ? DamagePercent : PercentHitScaledGivesAnAlly(Consumed);
	const int32 PutIntoOneBefore = ConsumedIntoOneHits;
	TArray<AActor*> StruckTogether = Targets;
	StruckTogether.Append(Rear);
	StruckTogether.Append(FromGround);
	// AND A ROW THAT MOVES THE USER TOWARD WHAT WAS STRUCK LEAVES THE BLOW'S OWN PULL OUT, for this swing's blows (Soul
	// Lash's skill enchantment, DTH-WHP-H-2, 2026-12-14). See `StrikePullsYouToFarthestStat`.
	//
	// SO DOES ONE THAT DRAGS WHAT IT HITS TO THE FARTHEST OF THEM (`PullsToFarthest=1`, the Void Whip's Crack Together,
	// 2026-12-21): who is farthest is known only when all are struck. Where each stands is noted now, before the blow.
	// A COPY CAST FROM ITS OWN PLACE MOVES NOBODY TOWARD WHAT IT STRUCK, so its blow keeps its pull.
	const bool bPullsTheUser = !bFreeRepeatHasOrigin && PullsYouToTheFarthest();
	TGuardValue<bool> LeavePullOut(bLeavesItsPullOut, bLeavesItsPullOut || bPullsTheUser || Params.bPullsToFarthest);
	// AND A STRIKE THAT A ROW PUTS AT A POINT PULLS TO THAT POINT: "Many Arms comes out of a point up to 10 meters away and drags
	// everything there, not to you" (VOI-WHP-U-1, approved by the owner 2026-12-23; `StrikeCastAtAimMetresStat`). NOT WHERE THE
	// POINT IS WHERE THE USE IS CAST FROM, whose body the enemy would be drawn into: the pull to it goes to the same place.
	const bool bPullsToItsPoint = bStrikesAtAFixedPoint && !bLeftAsAStormThisUse && CastAtAimCm() > 0.0f
		&& FVector::Dist2D(FixedStrikePoint, CastOrigin()) > 100.0f;
	TGuardValue<TOptional<FVector>> ToItsPoint(
		PullsThisUseToward, bPullsToItsPoint ? TOptional<FVector>(FixedStrikePoint) : PullsThisUseToward);
	// AND FOR EVERY OTHER ROW THAT PULLS, for its picture: the blow moves an enemy at once, and what took hold of it reached where it stood.
	TMap<AActor*, FVector> StoodAt;
	const bool bPullsWhatItHits = UCataclysmShapeParamRows::ListHolds(Params.ForcedMovement, TEXT("Pull"))
		|| UCataclysmShapeParamRows::ListHolds(Params.ForcedMovement, TEXT("Drag"));
	if (Params.bPullsToFarthest || bPullsWhatItHits)
	{
		for (AActor* Target : Targets)
		{
			if (IsValid(Target))
			{
				StoodAt.Add(Target, Target->GetActorLocation());
			}
		}
	}
	// THE ATTACK IS BEGUN HERE FOR TOUCH OFF'S BURSTS TOO, on the enemies struck each once, so a shotgun's second burst
	// on an enemy is not counted as a second enemy struck together.
	const bool bBeganForTheUser =
		(WearerStruck || !Rear.IsEmpty() || !FromGround.IsEmpty() || bBursts) && BeginAttackOn(StruckTogether);
	// THE AREA IT SWEEPS IS ITS REACH ROUND ITS APEX, for a row that asks where in it an enemy stands (2026-12-21), however
	// many enemies it can take: "for a strike around you or in front of you, your basic attack in melee included, the
	// centre is you" (the owner's page). NONE for one a minion deals at its own target, one turned onto one armoured enemy,
	// and one that strikes a ring of wall.
	// AND NONE FOR A LINE, which has no centre to stand near, or for one enemy struck in its turn.
	const bool bSweepsAnArea = !bDealtByMinion && !StruckAlone.IsValid() && RingCm <= 0.0f && !bAlongALine && !bOneInTurn;
	const float SweptCm = FMath::Max(ThisUseHitsAllWithinCm, SwingReachCm());
	FCataclysmAreaStrike Sweeping(*this, bSweepsAnArea ? AreaFor(Apex, SweptCm) : TOptional<FCataclysmStruckArea>(),
								  DamagePercent, MostTargets);
	Sweeping.Sweeps(AimDirection(), ThisUseHitsAllWithinCm > 0.0f ? 360.0f : SweptDegrees);
	if (DamagePercent >= 0.0f)
	{
		HitTargetsSharingWithAllies(Blows, DamagePercent, AlliesStruck);
	}
	else
	{
		HitScaledSharingWithAllies(Blows, Consumed, AlliesStruck);
	}
	// AND A HOLE STAYS WHERE IT WAS SWUNG, WHEN A ROW LEAVES ONE (Collapse, 2026-12-23): once the blow has fallen, so the blow's
	// own pull is done. See `LeavesAHoleSecondsStat`.
	LeaveAHoleAt(Apex);
	// OR THE CUT ITSELF (Erasure, 2026-12-23), once the blow has moved whom it moves.
	// IN THE AREA IT REALLY SWEPT, all round when a row's chance made this swing strike all round.
	LeaveTheCutStanding(Apex, SweptCm, ThisUseHitsAllWithinCm > 0.0f ? 360.0f : SweptDegrees, bToTheBodyEdge, UsersPercent,
						!Blows.IsEmpty());
	// WHOM THE SWING'S OWN BLOWS LANDED ON, WORKED OUT NOW: each further set of blows below empties the record of who evaded
	// (`EvadedLastBlow`), so asked after them an enemy that evaded the swing would read as struck by it.
	TArray<AActor*> Landed;
	for (AActor* Target : Targets)
	{
		if (BlowLandedOn(Target))
		{
			Landed.Add(Target);
		}
	}
	// AND WHOM THE BLOWS AT ITS BACK AND FROM ITS OWN GROUND LANDED ON, each asked right after its own.
	TArray<AActor*> LandedElsewhere;
	const auto NoteWhoItLandedOn = [this, &LandedElsewhere](const TArray<AActor*>& Struck)
	{
		for (AActor* One : Struck)
		{
			if (IsValid(One) && BlowLandedOn(One))
			{
				LandedElsewhere.Add(One);
			}
		}
	};
	if (!Rear.IsEmpty())
	{
		TGuardValue<TOptional<FCataclysmStruckArea>> Behind(StrikingArea, AreaFor(Apex, RearCm));
		HitTargets(Rear, UsersPercent * RearPercent / 100.0f);
		NoteWhoItLandedOn(Rear);
	}
	if (!FromGround.IsEmpty())
	{
		FCataclysmStruckArea RoundEachPatch;
		RoundEachPatch.Centres.Append(OwnGround);
		RoundEachPatch.RadiusCm = SwingReachCm();
		TGuardValue<TOptional<FCataclysmStruckArea>> FromPatches(StrikingArea, RoundEachPatch);
		HitTargets(FromGround, UsersPercent * FromGroundPercent / 100.0f);
		NoteWhoItLandedOn(FromGround);
	}
	if (WearerStruck)
	{
		StrikeTheWearerInItsDeployablesBlast(WearerStruck, UsersPercent);
	}
	if (bBeganForTheUser)
	{
		EndAttack();
	}

	// AND THE SPLINTERED ENEMIES NEAR THE USER ARE CUT TOO, WHEN A ROW SAYS SO (Absent Cut, 2026-12-23), after the blow. See
	// `StrikeAlsoCutsSplinteredWithinMetresStat`.
	AlsoCutTheSplintered(StruckTogether, UsersPercent);

	// AND A STAB FROM BEHIND THAT LANDED MOVES ITS USER BEHIND THE NEAREST OTHER ENEMY, for a row of
	// `RearHitMovesBehindNextMetresStat` (Emberpierce's skill enchantment, DEM-DAG-H-2, 2026-12-19). After every blow
	// of the swing, so the move is the stab's last act. Nothing moves without the row or without such a blow.
	MoveBehindTheNextAfterARearBlow();

	// AND THE FIRE SPREADS FROM WHERE EACH ONE WENT OUT, WHILE ASHEN EDGE RUNS: four metres around each consumed enemy,
	// for whatever skill consumed. Touch Off's own three metres are its bursts above. Nothing happens without the buff.
	IgniteAroundConsumed(Consumed);

	// AND THE CURSE GOES ON WHATEVER THE SWING TOUCHED. The Wand's Anathema:
	// "laying every curse you know on it for 10 seconds: Demonic resistance cut
	// by 40%, and madness on all of them". Until 2026-09-01 only the Debuff
	// shape applied a named effect, so a Strike stating one applied nothing.
	//
	// AFTER THE BLOW RATHER THAN BEFORE IT, so a Shred cutting resistance does
	// not also reduce the damage of the hit that applied it. The row reads
	// "damn everything ... for 350% weapon damage, setting it alight and laying
	// every curse", in that order.
	//
	// AND ONLY ON WHAT THE SWING TOUCHED. Issue #1156. The project owner's rule
	// of 2026-09-05: an evaded attack applies nothing it carries, because the hit
	// was unsuccessful. A named curse is the clearest case of it -- Shred,
	// Madness, Cripple and Weaken are what the sentence promises rather than a
	// side effect -- and until this they were laid on every target in reach
	// whether the swing connected or not.
	//
	// `BlowLandedOn` RATHER THAN A DAMAGE FIGURE, because the two differ in both
	// directions: a Support skill deals nothing by design and must still curse,
	// and an evaded blow reports a positive figure. That function answers true
	// for a target this skill never struck, which is what keeps the first of
	// those working. Asked above, straight after the swing's own blows.
	for (AActor* Target : Landed)
	{
		ApplyNamedEffectsTo(Target);
	}

	// AND EACH ENEMY THE BLOW LEFT SILENCED IS WATCHED UNTIL IT SCREAMS, WHEN A ROW SAYS SO (Silence, 2026-12-23).
	WatchForScreams(Landed);

	// AND THE WEAPON IS TORN OUT OF EACH ENEMY THAT WAS ALREADY PINNED, IF THE BLOW LANDED ON IT, WHEN A ROW SAYS SO, after
	// the blow, which lands as it does without the row (DEM-SPR-H-4, 2026-12-21). See `TearTheWeaponOutOf`.
	for (const TPair<AActor*, FVector>& Each : AlreadyPinned)
	{
		TearTheWeaponOutOf(Each.Key, Each.Value, TearPercent);
	}

	// AND EACH ENEMY FOUND ON THE FLOOR STAYS THERE LONGER, IF THE BLOW LANDED ON IT, WHEN A ROW SAYS SO, after the blow
	// (DEM-HAM-H-5, 2026-12-21). See `StrikeKeepsDownLongerSecondsStat`.
	for (AActor* Struck : Landed)
	{
		if (FoundDownThisSwing.Contains(Struck))
		{
			UCataclysmSkillEffects::KeepKnockedDownLonger(Self, Struck, KeptDownLongerSeconds);
		}
	}

	// AND EACH ENEMY A SWING BEFORE THE FINAL HIT LANDED ON IS RECORDED, for a row that reaches it (WAR-GAX-U-5).
	if (!bSwingingTheFinalHit && FinalHitReachesStruckCm() > 0.0f)
	{
		for (AActor* Struck : Landed)
		{
			StruckThisSpin.Add(Struck);
		}
	}

	// AND THE USER GOES TO THE FARTHEST OF THEM, WHEN A ROW SAYS SO, after the blow and what it carried, which is the
	// sentence's order: "drags you to the farthest enemy it struck" (DTH-WHP-H-2, 2026-12-14).
	if (bPullsTheUser)
	{
		PullTheUserToTheFarthestOf(Landed);
	}

	// AND THE OTHERS GO TO THE FARTHEST OF THEM, WHEN THE ROW SAYS SO: "Everything it hits is dragged to the farthest
	// enemy it hit" (the Void Whip's Crack Together, 2026-12-21).
	if (Params.bPullsToFarthest)
	{
		DragToTheFarthestOf(Landed, StoodAt);
		// AND THEY ARE BOUND THERE, WHEN A ROW SAYS SO (2026-12-23).
		BindTheDragged(Landed, StoodAt);
	}

	// AND IN THE SAME INSTANT THE CASTER'S OWN POISON, BLEED AND NECROSIS AROUND IT DEAL ALL THEY HAD LEFT, AND END, WHEN
	// THE ROW SAYS SO. Issue #2885, the Death draft's N15, slice DS4: the Fist's Quietus, "deliver the quietus to one
	// enemy for 400% weapon damage. In the same instant every Poison, Bleed and Necrosis you have laid on enemies within
	// 10 meters deals all the damage it had left, and ends." AFTER THE BLOW, the sentence's order, so the blow is not
	// struck at an enemy the cash-in has just killed. WITH EVERY SWING, WHETHER OR NOT ITS BLOW LANDED, a judgement:
	// the sentence ties the cash-in to the instant and not to the hit, so an evaded quietus still cashes them in.
	// Around where the use is cast from, the apex, which is the caster's own place unless a free start gave another.
	if (Params.CashInRadiusCm > 0.0f)
	{
		CashInOwnAilmentsAround(Apex);
		// AND A SHARE OF ALL IT DEALT GOES TO THE ENEMY STRUCK, WHEN A ROW SAYS SO (Quietus's skill enchantment, DTH-FST-U-1,
		// 2026-12-21). See `CashInDealtToStruckPercentStat`.
		DealTheCashInToTheStruck(Landed);
	}

	// AND THE CASTER'S OWN MINIONS INSIDE THE SWING EXPLODE, IF THE ROW SAYS SO, AND THEN EVERYTHING ELSE IT COMMANDS
	// STRIKES THE FIRST ENEMY THE SWING HIT. Issue #2885, the Death draft's N3 and N4: the Greatsword's Gravebell,
	// "every minion of yours the arc passes through explodes, and every other creature you command strikes the first
	// enemy the arc hit, wherever it is standing". In that order, the sentence's, so a minion the arc exploded is not
	// also ordered.
	//
	// THE SAME AREA THE ENEMIES WERE FOUND IN, the cone at the apex, or every direction when a row rolled that this use
	// hits all around (`ThisUseHitsAllWithinCm`); a cone of 360 degrees is a ring.
	// ASKED OF EVERY SWING since the finishing of the Death Cataclysm (2026-11-26): whether its minions go off is asked
	// inside `DetonateOwnMinionsWhere` (the row's key, or Lit Fuse).
	// NOT OF A STRIKE AT ONE ENEMY IN ITS TURN: it has no area, and the flicker it copies detonates nothing where it arrives.
	if (!bOneInTurn)
	{
		const bool bAllAround = ThisUseHitsAllWithinCm > 0.0f;
		const float Reach = bAllAround ? FMath::Max(ThisUseHitsAllWithinCm, SwingReachCm()) : SwingReachCm();
		const float Arc = bAllAround ? 360.0f : ArcDegrees();
		const FVector Facing = AimDirection();
		DetonateOwnMinionsWhere([&Apex, &Facing, Reach, Arc](const AActor& Minion)
		{
			return UCataclysmTargeting::IsActorInCone(Apex, Facing, &Minion, Reach, Arc);
		}, StartsFrom.Body.Get());
	}

	// THE FIRST ENEMY THE SWING STRUCK THAT IT LEFT STANDING, a judgement of slice DS2: the search answers nearest
	// first, and a creature ordered onto one the swing has just killed would strike nothing. Nobody is ordered when the
	// swing killed everything it struck.
	if (Params.bCommandStrike)
	{
		for (AActor* Target : Targets)
		{
			if (IsValid(Target) && !UCataclysmSkillEffects::IsDead(Target))
			{
				OrderEveryCommandedStrikeOn(Target);
				break;
			}
		}
	}

	// AND WHOEVER STANDS NEAR RUNS IF THE SWING KILLED WHAT IT STRUCK, WHEN A ROW SAYS SO (Swallow, 2026-12-23), by the test
	// the cooldown's return asks below. See `KillFrightensWithinMetresStat`.
	FrightenAfterAKill(Targets);

	// AND THE COOLDOWN COMES BACK IF THE SWING KILLED WHAT IT STRUCK, WHEN THE ROW SAYS SO. Issue #2885, the Death
	// draft's N9, slice DS4, built for the Sword's Mercy Stroke, "if the stroke kills, the sword is ready to strike again
	// at once". Mercy Stroke refunds its mana instead since 2026-12-16 (below); the Void Fist's Swallow states
	// `RefundsCooldown=Self` since 2026-12-21, whose `KillsBelowPercent` kills before this is asked.
	// Emberhaul's test at its arrival (`UCataclysmMovementSkill`), asked of the targets this swing struck and not of a
	// death anywhere: dead, or at no health, whichever of the two its death path reached first. LAST, after everything
	// the swing does, so a kill by its curse or its cash-in in the same instant counts as the stroke's. Nothing for a
	// strike stating no `RefundsCooldown`, which was every strike before slice DS4.
	// AND THE MANA, SINCE 2026-12-16, by the same test: Mercy Stroke's "If the stroke kills, its mana cost is refunded",
	// when Heavy skills lost the cooldown it used to return. What this use took from the mana pool, once.
	if ((!Params.RefundsCooldown.IsEmpty() || Params.bRefundsMana) && !Targets.IsEmpty())
	{
		for (AActor* Target : Targets)
		{
			if (UCataclysmSkillEffects::IsDead(Target) || AtNoHealth(Target))
			{
				if (!Params.RefundsCooldown.IsEmpty())
				{
					RefundCooldown();
				}
				if (Params.bRefundsMana)
				{
					RefundManaPaidThisUse();
				}
				break;
			}
		}
	}

	// AND THE SWING IS DRAWN, WHICH UNTIL ISSUE #811 IT WAS NOT. This is the one
	// place a Strike swings, so it is the one place the arc has to be spawned
	// from; every repeating strike reaches here through Repeat and Finish as
	// well, so a spin draws an arc per interval rather than one at the start.
	//
	// DRAWN WHETHER OR NOT ANYTHING WAS HIT, and that is deliberate and the
	// opposite of what the impact burst does. UCataclysmImpactEffect::ShouldDrawFor
	// refuses to draw for a blow that connected with nothing, because that effect
	// means "that landed". This one means "you swung", and a swing that misses
	// still happened -- a player who saw nothing when they hit thin air would
	// read it as the button not working.
	// COLOURED FROM THE SKILL AND NOT ONLY FROM THE CASTER. A player's damage
	// carries no type by design, so asking the caster alone would draw every
	// player swing white -- which is what every other effect in the project
	// still does. Issue #803. `ElementTag` is the skill's own `Element.*` tag
	// out of the Weapon Skills sheet.
	// AND A WAVE GOES ON THROUGH THE ARC, WHEN A ROW SAYS SO (Grim Swath's skill enchantment, DTH-GAX-H-3, 2026-12-14),
	// for its share of the figure an unconsumed enemy was struck for. See `StrikeWaveMetresStat`.
	if (!bStrikingForTheRing && !bDealtByMinion && WaveDamagePercent() > 0.0f && WaveReachCm() > ScaledRadiusCm())
	{
		BeginTheWave(Apex, AimDirection(), UsersPercent, Targets);
	}

	// DRAWN WHERE THE SWING WAS MADE, the apex above. Ruled 2026-10-14. AND EACH SWING OF A SPIN FURTHER ROUND THAN THE
	// LAST, so a strike that hits on every side is seen on every side (issue #813).
	//
	// OR THE SKILL'S OWN EFFECTS IN ITS PLACE (2026-12-22): one line or arc as long as the swing reaches, the way it was aimed, and one on
	// each enemy its blow landed on. TOWARD THE ENEMY ONLY FOR A SWING AT ONE: an arc over several goes where they were searched for, and
	// so where the body, the slag and the cracks go (2026-12-23).
	if (DrawsItsOwnEffects())
	{
		// A STRIKE WIDENED TO A HALF OR A WHOLE CIRCLE DRAWS THAT, toward the aim and as far as it reaches (2026-12-23), and its own line or
		// arc with it only when that is an arc: a stab's line toward one of many would hide who else was struck. NOT ONE THAT STILL
		// TAKES ONE ENEMY: its line goes to that enemy, wherever round the user it stands.
		const bool bManyAtOnce = !bOneInTurn && !bAlongALine && (ThisUseHitsAllWithinCm > 0.0f || MostTargets != 1);
		const float Widened = bManyAtOnce ? WidenedToDegrees(SweptDegrees) : 0.0f;
		const FVector Aimed = AimDirection();
		const bool bAtOneEnemy = Widened <= 0.0f && !Targets.IsEmpty() && Targets[0]
			&& (MostTargets == 1 || bOneInTurn || bDealtByMinion || StruckAlone.IsValid());
		const FVector* const OneStoodAt = bAtOneEnemy ? StoodAt.Find(Targets[0]) : nullptr;
		FVector Way = OneStoodAt ? *OneStoodAt - Apex : bAtOneEnemy ? Targets[0]->GetActorLocation() - Apex : Aimed;
		Way.Z = 0.0f;
		// AT THE ENEMY ITSELF when each is struck in its turn: the stroke begins as far before it as a sword reaches, because
		// an effect sized by its length would else be as wide as the search. And nothing for a swing that finds nobody.
		//
		// AND THE BURST OF AN IMAGE, for Echo cast by a trap or a gadget (2026-12-23): nobody swings.
		if (Params.bBurstsAsAnImage)
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, Apex, Apex);
		}
		else if (bOneInTurn)
		{
			if (!Targets.IsEmpty() && Targets[0])
			{
				const FVector There = Targets[0]->GetActorLocation();
				DrawItsOwnEffects(ECataclysmVisualMoment::Way, There - Way.GetClampedToMaxSize(OneInTurnDrawnCm), There, Targets[0]);
			}
		}
		// AND THE GREATER BLOW A SPIN ENDS WITH, for a skill that has a look for it (Pyroclasm).
		//
		// A SKILL WITH A LOOK OF ITS OWN FOR THE WIDENED BLOW HAS THAT IN ITS ARC'S PLACE ("a whole circle in place of half of one", The
		// Whole Weight), and one without keeps its arc under the common one (Molten Cleave).
		else if (Widened <= 0.0f
				 || (Params.AngleDegrees >= 90.0f
					 && !FCataclysmSkillVisuals::HasFor(LooksAs(), Widened >= 270.0f ? ECataclysmVisualMoment::AllRound
																					 : ECataclysmVisualMoment::HalfRound)))
		{
			// WHERE A ROW GATHERS THEM AT THE AIM, what a strike all round leaves is seen there, where they lie, and not at the user's feet.
			const float GatherCm = Params.AngleDegrees >= 360.0f ? GathersAtAimWithinCm() : 0.0f;
			const FVector Gathered = GatherCm > 0.0f ? AimedPointWithin(GatherCm) : Apex;
			const FVector Begins(Gathered.X, Gathered.Y, Apex.Z);
			DrawItsOwnEffects(bSwingingTheFinalHit ? ECataclysmVisualMoment::Finish : ECataclysmVisualMoment::Way, Begins,
							  // TO WHERE IT STOOD for one that is pulled, which is where the blow took hold of it.
							  OneStoodAt && !bAlongALine ? *OneStoodAt
								  : Begins + (bAlongALine ? Aimed * Params.StrikeLineCm : Way.GetSafeNormal() * ScaledRadiusCm()),
							  bAtOneEnemy ? Targets[0] : nullptr);
		}
		if (Widened > 0.0f)
		{
			DrawASweep(Apex, Apex + Aimed * 100.0f, FMath::Max(ThisUseHitsAllWithinCm, SwingReachCm()), Widened >= 270.0f);
		}
		// AND THE GROUND BREAKS WHERE HEAVIEST BODY MOVED THE STRIKE, as at a landing: the pit itself opens under the user, which draws only
		// what happened there (Break the World). NOT FOR A WALL, which is a line and no strike all round.
		if (!Params.Terrain.IsEmpty() && ACataclysmTerrain::KindFromCell(Params.Terrain) != ECataclysmTerrainKind::Wall
			&& FVector::DistSquared2D(Apex, CastOrigin()) > FMath::Square(50.0))
		{
			DrawTheStrikeAt(Apex, SwingReachCm());
		}
		// `Landed` AND NOT `BlowLandedOn`, whose record the blows since the swing's own have emptied. AND WITH ONE IN TURN THE FIRE
		// GOES ON PAST THE ENEMY, away from the device, as the flicker's goes away from the user.
		//
		// AND WHEN EVERY FIRE WENT INTO ONE ENEMY, ON THAT ONE ALONE (Extinction, DEM-SW-U-5): the others were not struck. Their fire flies
		// there, and what follows is as large as there were fires. The fires fly to one that evades too; nothing bursts on it.
		if (AActor* const AllInto = ConsumedIntoOneHits > PutIntoOneBefore ? ConsumedIntoOneLastTarget.Get() : nullptr)
		{
			TArray<AActor*> Others = Consumed;
			Others.Remove(AllInto);
			for (const AActor* One : CataclysmSkillVisualRows::NearestOf(Others, AllInto->GetActorLocation(), CataclysmSkillVisualRows::StruckAtOnce))
			{
				DrawFireLeaping(One->GetActorLocation(), *AllInto);
			}
			if (Landed.Contains(AllInto))
			{
				DrawOnTheStruck(MakeArrayView(&AllInto, 1), Apex);
				FCataclysmSkillVisuals::PlaySpent(*Self, *AllInto, LooksAs(), TypeItsEffectsAreDrawnAs(),
												  static_cast<float>(Consumed.Num()) / CataclysmSkillVisualRows::StruckAtOnce);
			}
		}
		else
		{
			DrawOnTheStruck(Landed, Apex, bOneInTurn ? Way : FVector::ZeroVector);
		}
		DrawOnTheStruck(LandedElsewhere, Apex);
		// AND WHOEVER THE BLOW ITSELF KILLED IS EATEN TOO, by a skill that eats (Swallow). One that what is left kills was shown already.
		if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Eaten))
		{
			for (AActor* Struck : Landed)
			{
				if (IsValid(Struck) && UCataclysmSkillEffects::IsDead(Struck))
				{
					DrawAsEaten(*Struck);
				}
			}
		}
		// AND FOR TOUCH OFF THE SPARK THAT RUNS TO EACH FIRE, AND WHAT BURSTS THERE: a circle, or the cone a row throws away from the user.
		if (bBursts)
		{
			const float ConeCm = BurstIsACone() ? ConsumeSpreadConeCmWithRows() * AreaOfEffectMultiplier() : 0.0f;
			for (const AActor* One : CataclysmSkillVisualRows::NearestOf(Consumed, Apex, CataclysmSkillVisualRows::StruckAtOnce))
			{
				const FVector There = One->GetActorLocation();
				DrawFireLeaping(Apex, *One);
				if (ConeCm > 0.0f)
				{
					// AS `EnemiesTheConeReaches` AIMS IT.
					FVector Off = (There - CastOrigin()).GetSafeNormal2D();
					Off = Off.IsNearlyZero() ? Self->GetActorForwardVector().GetSafeNormal2D() : Off;
					DrawAsAnyStrike(ECataclysmVisualMoment::LineAhead, There, There + Off * ConeCm, ConeCm, One);
				}
				else
				{
					DrawAsAnyStrike(ECataclysmVisualMoment::Rupture, There, There, Params.ConsumeRadiusCm * AreaOfEffectMultiplier(), One);
				}
			}
		}
	}
	else if (bOneInTurn)
	{
		// AT THE ENEMY STRUCK AND NO WIDER THAN A SWORD REACHES: a ring as wide as the search would show a blow on everybody.
		for (const AActor* Struck : Targets)
		{
			UCataclysmStrikeEffect::PlayAt(Self, Struck->GetActorLocation(), AimDirection(),
										   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), OneInTurnDrawnCm);
		}
	}
	else if (bAlongALine)
	{
		// ALONG THE WHOLE LINE, one beside the other, each as wide as the line.
		const float WideCm = FMath::Max(ScaledRadiusCm(), 100.0f);
		for (float Cm = WideCm; Cm < Params.StrikeLineCm + WideCm; Cm += 2.0f * WideCm)
		{
			UCataclysmStrikeEffect::PlayAt(Self, Apex + AimDirection() * Cm, AimDirection(),
										   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), WideCm);
		}
	}
	else
	{
		UCataclysmStrikeEffect::PlayAt(Self, Apex,
								   UCataclysmStrikeEffect::DirectionOfSwing(AimDirection(), SwingsMade,
																			ArcDegrees() >= 360.0f),
								   UCataclysmStrikeEffect::DamageTypeFor(
									   Self, ElementTag()),
								   ScaledRadiusCm());
	}

	// AND BEHIND, FOR A SWING A ROW CRACKS THERE AS WELL (Searing Lash's skill enchantment, DEM-WHP-H-5, 2026-12-21).
	if (CracksBack > 0.0f && DrawsItsOwnEffects())
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Way, Apex, Apex - AimDirection().GetSafeNormal2D() * ScaledRadiusCm());
	}
	else if (CracksBack > 0.0f)
	{
		UCataclysmStrikeEffect::PlayAt(Self, Apex, -AimDirection(),
									   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), ScaledRadiusCm());
	}

	// AND FROM EACH PATCH OF ITS OWN GROUND IT WAS SWUNG FROM (DEM-GAX-H-6, 2026-12-21), as wide as those swings struck.
	const float PatchesWidened = ThisUseHitsAllWithinCm > 0.0f ? 0.0f : WidenedToDegrees(ArcDegrees());
	for (const FVector& Middle : OwnGround)
	{
		if (DrawsItsOwnEffects())
		{
			// AS HIGH AS THE SWING ITSELF: the middle of a patch lies on the floor.
			const FVector From(Middle.X, Middle.Y, Apex.Z);
			DrawItsOwnEffects(ECataclysmVisualMoment::Way, From, From + AimDirection().GetSafeNormal2D() * ScaledRadiusCm());
			if (PatchesWidened > 0.0f)
			{
				DrawASweep(From, From + AimDirection() * 100.0f, SwingReachCm(), PatchesWidened >= 270.0f);
			}
			continue;
		}
		UCataclysmStrikeEffect::PlayAt(Self, Middle, AimDirection(),
									   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), ScaledRadiusCm());
	}

	// AND THE USER IS CARRIED TOWARD THE NEAREST ENEMY, WHEN A ROW SAYS SO, after the swing and its drawing, every swing
	// whether or not it struck (Pyroclasm's skill enchantment, DEM-GAX-U-5, 2026-12-14). See
	// `StrikeTurnsCarryYouMetresStat`.
	const float CarriedCm = TurnCarriesYouCm();
	if (CarriedCm > 0.0f)
	{
		CarryTheUserTowardTheNearest(CarriedCm);
	}

	// AND A BLADE IS THROWN AT THE NEAREST ENEMY BEYOND THE SWING'S REACH, WHEN A ROW SAYS SO, every swing whether or
	// not it struck (Bladestorm's skill enchantment, WAR-SW-U-1, 2026-12-18), for what this swing dealt. Not for a strike
	// the ring or a minion deals, as the wave is not. See `StrikeThrowsBeyondReachMetresStat`.
	const float BladeReachCm = (bStrikingForTheRing || bDealtByMinion) ? 0.0f : ThrowsBeyondReachCm();
	if (BladeReachCm > ScaledRadiusCm())
	{
		const bool bScalesForTheBlade = !Params.ScalingSource.IsEmpty()
			&& (Params.IncreasedDamagePer > 0.0f || Params.MoreDamagePer > 0.0f);
		ThrowABladeBeyondReach(BladeReachCm, DamagePercent >= 0.0f
				? DamagePercent
				: ScaledDamagePercent(bScalesForTheBlade ? ScalingUnits(0, false) : 0.0f));
	}

	++SwingsMade;
	return Targets.Num();
}

bool UCataclysmStrikeSkill::NoWallHides(const AActor* Enemy, const FVector& From, const AActor* Device, const AActor* User)
{
	const UWorld* World = IsValid(Enemy) ? Enemy->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	// "THE ENEMIES YOU CAN SEE": what a flicker asks (`UCataclysmMovement::CanSee`), from the place it is cast from.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmOneInTurnSight), /*bInTraceComplex=*/false, Enemy);
	Query.AddIgnoredActor(Device);
	Query.AddIgnoredActor(User);
	const FVector There = Enemy->GetActorLocation();
	FHitResult Blocked;
	return !World->LineTraceSingleByChannel(Blocked, FVector(From.X, From.Y, There.Z), There, ECC_Visibility, Query);
}

AActor* UCataclysmStrikeSkill::WhoseTurnItIs(const TArray<AActor*>& Found, const FVector& From) const
{
	AActor* Next = nullptr;
	int32 Fewest = MAX_int32;
	for (AActor* Enemy : Found)
	{
		const int32* const Times = IsValid(Enemy) ? TimesStruckInTurn.Find(Enemy) : nullptr;
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || (Times ? *Times : 0) >= Fewest
			|| !NoWallHides(Enemy, From, FreeRepeatCastBy.Get(), Avatar()))
		{
			continue;
		}
		Next = Enemy;
		Fewest = Times ? *Times : 0;
	}
	return Next;
}

void UCataclysmStrikeSkill::Repeat()
{
	// A GADGET DESTROYED IN THE MIDDLE ENDS ITS COPY, with no closing blow.
	if (ItsGadgetIsGone())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		return;
	}
	// NO SWING PAST THE SPIN'S COUNT, issue #3019. A frame long enough to cover two intervals runs this more than once
	// in one tick, and could otherwise run it past the swing due at `Duration` before `Finish` clears the timer.
	if (SpinRepeatsMade >= RepeatsInTheSpin())
	{
		return;
	}
	++SpinRepeatsMade;
	// ONE TURN OF THE BODY FOR EACH (2026-12-23). The clip goes on for two fifths of an interval after its turn is over, while the
	// next one blends in, so it is fitted to that much more.
	MakeItsOwnMovement(ECataclysmMovementPart::Again, SpinInterval * 1.4f);
	SwingOnce();
}

void UCataclysmStrikeSkill::Finish()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RepeatTimer);
	}
	if (ItsGadgetIsGone())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		return;
	}

	// AND THE SWING DUE AT THIS INSTANT, IF THE REPEAT HAS NOT MADE IT YET. Issue #3019. The last repeat and this
	// finish fall due at the same moment -- `Duration` is a whole number of intervals for every spinning row -- and the
	// engine's timer heap does not say which of two timers due together runs first. When this ran first it cleared the
	// repeat and the cast was a swing short: six swings rather than seven for a 3 s spin at 0.5 s, so a row spreading a
	// total over the cast dealt six sevenths of it. Made here, the count is the same whichever ran first.
	if (SpinRepeatsMade < RepeatsInTheSpin())
	{
		++SpinRepeatsMade;
		SwingOnce();

		// A SWING THAT ENDED THE SKILL ENDS THE SPIN, as the first swing's does above: no final hit after it.
		if (!IsActive())
		{
			return;
		}
	}

	// A DEATH IN THE LAST LASH ADDED ANOTHER: the spin goes on for it (Many Arms, 2026-12-23).
	if (const int32 StillOwed = RepeatsInTheSpin() - SpinRepeatsMade; StillOwed > 0 && LashesAddedByDeaths > 0)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(RepeatTimer, this, &UCataclysmStrikeSkill::Repeat, SpinInterval,
											  /*bLoop=*/true, /*InFirstDelay=*/SpinInterval);
			World->GetTimerManager().SetTimer(FinishTimer, this, &UCataclysmStrikeSkill::Finish,
											  SpinInterval * StillOwed, /*bLoop=*/false);
			return;
		}
	}

	// Pyroclasm: "the final hit at the end of the spin deals 300% weapon damage
	// to all affected enemies". Its own figure, so it overrides the row's figure a swing.
	if (Params.FinalHitPercent > 0.0f)
	{
		MakeItsOwnMovement(ECataclysmMovementPart::End);
		TGuardValue<bool> Final(bSwingingTheFinalHit, true);
		SwingOnce(Params.FinalHitPercent);
		StrikeASecondTime(Params.FinalHitPercent);
	}
	StruckThisSpin.Reset();

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

// --------------------------------------------------------------------------
// Backswing and The Whole Weight -- the two Strikes that are held
// --------------------------------------------------------------------------

UCataclysmStrikeSkill* UCataclysmStrikeSkill::HeldSwingOn(const AActor* Who)
{
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return nullptr;
	}

	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		UCataclysmStrikeSkill* Running =
			Cast<UCataclysmStrikeSkill>(Spec.GetPrimaryInstance());

		// A HELD SWING AND NOTHING ELSE. Two other kinds of Strike can be found
		// running here -- a spin part way through its duration, and Buried Fire
		// with its sword in the ground -- and neither is drawn back. The flag is
		// what says which, rather than the row's parameters, because it is also
		// false again the moment the swing goes.
		if (Running && Running->bHolding)
		{
			return Running;
		}
	}

	return nullptr;
}

bool UCataclysmStrikeSkill::HoldStopsWalking(const AActor* Who)
{
	const UCataclysmStrikeSkill* Held = HeldSwingOn(Who);
	return Held && Held->WalksWhileHoldingPercent() <= 0.0f;
}

float UCataclysmStrikeSkill::HeldWalkPercentOn(const AActor* Who)
{
	const UCataclysmStrikeSkill* Held = HeldSwingOn(Who);
	return Held ? Held->WalksWhileHoldingPercent() : 0.0f;
}

bool UCataclysmStrikeSkill::HoldBreaksOn(const TCHAR* What) const
{
	if (Params.ChargeBreaksOn.IsEmpty() || !What)
	{
		return false;
	}

	// COMMA SEPARATED, the same way `Requires` and `Immune` are read. No row
	// names two today; Backswing names `Stagger`, The Whole Weight `Death` and
	// Inexorable `None`.
	TArray<FString> Named;
	Params.ChargeBreaksOn.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
	for (const FString& One : Named)
	{
		if (One.TrimStartAndEnd().Equals(What, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool UCataclysmStrikeSkill::HoldForbids(const TCHAR* What) const
{
	if (Params.HoldForbids.IsEmpty() || !What)
	{
		return false;
	}

	// COMMA SEPARATED, the same way `Immune` and `ChargeBreaksOn` are read. The
	// Whole Weight names two: `Acting, Healing`.
	TArray<FString> Named;
	Params.HoldForbids.ParseIntoArray(Named, TEXT(","), /*InCullEmpty=*/true);
	for (const FString& One : Named)
	{
		if (One.TrimStartAndEnd().Equals(What, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool UCataclysmStrikeSkill::AHeldSwingForbids(const AActor* Who,
											  const TCHAR* What)
{
	const UCataclysmStrikeSkill* Held = HeldSwingOn(Who);
	return Held && Held->HoldForbids(What);
}

void UCataclysmStrikeSkill::BeginTheHold()
{
	UWorld* World = GetWorld();

	bHolding = true;
	HoldTheBlowBack();
	BlowsTakenWhileHolding = 0;
	ReleasedAtPercent = 0.0f;
	SwingsMade = 0;
	HoldBeganAtSeconds = World ? World->GetTimeSeconds() : 0.0f;

	// THE HOLD LETS GO BY ITSELF AT `ChargeTime`. Neither row offers anything
	// for holding longer, and a hold that waited for the key would leave a
	// player who kept it down rooted until something killed them.
	//
	// NO WORLD MEANS NO TIMER AND THE HOLD STAYS UP, which is the state every
	// automation test runs in: a world made by `UWorld::CreateWorld` is never
	// ticked, so no timer set in one ever fires. `LetTheHoldFinish` and
	// `ReleaseTheSwing` are public for exactly that reason.
	if (World && Params.ChargeTime > 0.0f)
	{
		World->GetTimerManager().SetTimer(
			HoldTimer, this, &UCataclysmStrikeSkill::LetTheHoldFinish,
			Params.ChargeTime, /*bLoop=*/false);
	}

	// THE PRESS HAS WORKED THE WALKING SPEED OUT ALREADY, for a use that slows, and nothing was held then.
	RefreshTheWalkForTheHold();

	// AND WHAT IS SEEN OF IT (2026-12-23): a stance for as long as it is held, and what shows on the weapon grows with the hold.
	AActor* const Self = Avatar();
	if (World && Self && !bFreeRepeatHasOrigin && DrawsItsOwnEffects())
	{
		const float Begins = HowFullItsBlowIs();
		HoldLooks = FCataclysmSkillVisuals::BeginLasting(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::While, Begins);
		HoldLooks.Append(FCataclysmSkillVisuals::BeginOnWeaponAndShoulders(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), Begins));
		ShowHowFullTheHoldIs();
		World->GetTimerManager().SetTimer(HoldLooksTimer, this, &UCataclysmStrikeSkill::ShowHowFullTheHoldIs, 0.1f, /*bLoop=*/true);
	}
	HoldItsMovement();
	if (const FCataclysmSkillMovement* const Falls =
			bHoldsAMovement ? FCataclysmSkillMovements::Find(LooksAs(), ECataclysmMovementPart::End, 0) : nullptr)
	{
		// THE BODY BEGINS AS LONG BEFORE THE BLOW AS ITS CLIP TAKES TO IT. One let go sooner begins with its blow.
		const float Marked = UCataclysmSwingTiming::MarkedStrikeSeconds(FCataclysmSkillMovements::ClipAt(Falls->Path));
		const float Sooner = FMath::Max(Marked - Falls->From, 0.0f);
		if (World && Sooner > 0.0f && Params.ChargeTime > Sooner)
		{
			World->GetTimerManager().SetTimer(BodyFallsTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				LetGoOfItsMovement(/*bGivenUp=*/false, /*bAlways=*/true);
			}), Params.ChargeTime - Sooner, /*bLoop=*/false);
		}
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' is drawn back. It goes in %.1f seconds, or sooner if let "
			 "go, for between %.0f%% and %.0f%%."),
		*SkillName, Params.ChargeTime, ChargedDamagePercent(0.0f),
		ChargedDamagePercent(Params.ChargeTime));
}

void UCataclysmStrikeSkill::StopHolding()
{
	bHolding = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HoldTimer);
		World->GetTimerManager().ClearTimer(HoldLooksTimer);
		World->GetTimerManager().ClearTimer(BodyFallsTimer);
	}
	FCataclysmSkillVisuals::EndLasting(HoldLooks);
	RefreshTheWalkForTheHold();
}

float UCataclysmStrikeSkill::ShareOfTheHold(float Percent) const
{
	const float Least = Params.MinDamagePercent > 0.0f ? Params.MinDamagePercent : ScaledDamagePercent(0.0f);
	const float Most = FMath::Max(Params.MaxDamagePercent, Least);
	return Most > Least ? FMath::Clamp((Percent - Least) / (Most - Least), 0.0f, 1.0f) : 1.0f;
}

void UCataclysmStrikeSkill::ShowHowFullTheHoldIs() const
{
	FCataclysmSkillVisuals::SetStrength(HoldLooks, HowFullItsBlowIs());
}

float UCataclysmStrikeSkill::SecondsItsWeaponHeats() const
{
	return Params.ChargeTime > 0.0f ? Params.ChargeTime : Super::SecondsItsWeaponHeats();
}

float UCataclysmStrikeSkill::HowFullItsBlowIs() const
{
	if (Params.bDisarmsUntilRecalled && Params.GroundDuration > 0.0f)
	{
		const ACataclysmPlantedWeapon* const Sword = ACataclysmPlantedWeapon::HeldBy(Avatar());
		return Sword ? FMath::Clamp(Sword->SecondsPlanted() / Params.GroundDuration, 0.0f, 1.0f) : 0.0f;
	}
	if (Params.ChargeTime <= 0.0f)
	{
		// THE SECOND BLOW OF A HELD SWING was held as long as the first.
		return bLaterBlowOfAUse ? FirstBlowsFigures.HowFullItWas : Super::HowFullItsBlowIs();
	}
	return ShareOfTheHold(bHolding ? ChargedDamagePercent(SecondsOfHoldSoFar()) : ReleasedAtPercent);
}

void UCataclysmStrikeSkill::RefreshTheWalkForTheHold() const
{
	if (ACataclysmPlayerCharacter* Walker = Cast<ACataclysmPlayerCharacter>(Avatar()))
	{
		Walker->RefreshMovementSpeed();
	}
}

float UCataclysmStrikeSkill::SecondsOfHoldSoFar() const
{
	const UWorld* World = GetWorld();
	if (!World || !bHolding)
	{
		return 0.0f;
	}

	// CLAMPED TO THE ROW'S OWN LENGTH, because the ceiling is the ceiling. The
	// timer normally gets there first; this is what holds if a frame ran long.
	return FMath::Clamp(World->GetTimeSeconds() - HoldBeganAtSeconds,
						0.0f, Params.ChargeTime);
}

float UCataclysmStrikeSkill::ChargedDamagePercent(float SecondsOfHold) const
{
	// A ROW STATING NO FLOOR DOES NOT RAMP WITH TIME. The Whole Weight: what
	// raises its blow is `MoreDamagePer=8` with `ScalingSource=HitTaken`, which
	// `ScaledDamagePercent` already applies and `MaxDamagePercent` already caps.
	// Handing it a time ramp as well would charge one sentence twice.
	if (Params.MinDamagePercent <= 0.0f)
	{
		return ScaledDamagePercent(ScalingUnits(/*ConsumedCount=*/0,
												/*bThisTargetConsumed=*/false));
	}

	// A CEILING IS NOT REQUIRED. A row stating a floor and no ceiling holds
	// still at its floor rather than rising to zero.
	const float Floor = Params.MinDamagePercent;
	const float Ceiling = Params.MaxDamagePercent > 0.0f
		? FMath::Max(Params.MaxDamagePercent, Floor)
		: Floor;

	// AND A ROW WITH NO `ChargeTime` NEVER REACHES HERE THROUGH THE SKILL, but
	// a test or a mis-generated row could, and dividing by it is the one thing
	// in this function that could go wrong.
	if (Params.ChargeTime <= 0.0f)
	{
		return Ceiling;
	}

	const float Share = FMath::Clamp(SecondsOfHold / Params.ChargeTime, 0.0f, 1.0f);
	return FMath::Lerp(Floor, Ceiling, Share);
}

int32 UCataclysmStrikeSkill::ReleaseTheSwing()
{
	if (!bHolding)
	{
		return 0;
	}

	const float Held = SecondsOfHoldSoFar();
	ReleasedAtPercent = ChargedDamagePercent(Held);

	// THE FLAG GOES DOWN BEFORE THE BLOW, not after it. `SwingOnce` reaches
	// `ApplyHit`, which can kill what it touches, and a death reaches
	// `UCataclysmSkillEffects::MarkDead` -- so a swing that is still marked as
	// held could be broken by the consequences of its own blow.
	StopHolding();
	LetGoOfItsMovement(/*bGivenUp=*/false, /*bAlways=*/true);

	// WHERE IT STARTS IS CHOSEN NOW, by where the player aims as it is let go. See `ChooseWhereItStarts`.
	ChooseWhereItStarts();
	const int32 Caught = SwingOnce(ReleasedAtPercent);
	StrikeASecondTime(ReleasedAtPercent);

	// AND THE BURNING GROUND, THE SAME WAY AN ORDINARY STRIKE LEAVES IT. Neither
	// held row states any today, so this is inert for both; leaving it out would
	// make a third charged row silently drop the rider every other Strike has.
	if (Avatar())
	{
		LeaveGroundAt(CastOrigin());
		// AND A ROW'S ZONE, as the ordinary strike leaves it. Ruled 2026-10-06.
		LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, CastOrigin());
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' was let go after %.2f of %.1f seconds, landing for %.0f%% "
			 "on %d enemies after %d blows taken."),
		*SkillName, Held, Params.ChargeTime, ReleasedAtPercent, Caught,
		BlowsTakenWhileHolding);

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
	return Caught;
}

void UCataclysmStrikeSkill::LetTheHoldFinish()
{
	if (!bHolding)
	{
		return;
	}

	// THE CEILING, TAKEN FROM THE ROW RATHER THAN FROM THE CLOCK. The timer
	// fired at exactly `ChargeTime`, so asking the world what time it is could
	// only introduce a disagreement with the thing that just woke this up.
	ReleasedAtPercent = ChargedDamagePercent(Params.ChargeTime);

	StopHolding();
	// UNLESS IT HAS BEGUN TO FALL ALREADY, as it has in a game.
	LetGoOfItsMovement(/*bGivenUp=*/false, /*bAlways=*/true);

	// AND WHERE IT STARTS IS CHOSEN NOW, as for one let go sooner.
	ChooseWhereItStarts();
	const int32 Caught = SwingOnce(ReleasedAtPercent);
	StrikeASecondTime(ReleasedAtPercent);

	if (Avatar())
	{
		LeaveGroundAt(CastOrigin());
		// AND A ROW'S ZONE, as the ordinary strike leaves it. Ruled 2026-10-06.
		LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, CastOrigin());
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' was held its full %.1f seconds, landing for %.0f%% on %d "
			 "enemies after %d blows taken."),
		*SkillName, Params.ChargeTime, ReleasedAtPercent, Caught,
		BlowsTakenWhileHolding);

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

void UCataclysmStrikeSkill::BreakTheHold(const FString& What)
{
	if (!bHolding)
	{
		return;
	}

	ReleasedAtPercent = 0.0f;
	StopHolding();

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' was broken by %s after %.1f seconds. Nothing lands."),
		*SkillName, *What, Params.ChargeTime);

	// CANCELLED RATHER THAN ENDED, so anything else watching for an interrupted
	// skill agrees with what happened. `UCataclysmSkillTemplate::EndAbility`
	// clears its swing timer only on a cancel, for the same reason.
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true,
			   /*bWasCancelled=*/true);
}

void UCataclysmStrikeSkill::NoteBlowTakenWhileHolding(AActor* Striker, bool bWasMelee)
{
	if (!bHolding)
	{
		return;
	}
	++BlowsTakenWhileHolding;

	// AND A MELEE ATTACKER IS CUT, WHEN A ROW SAYS SO (Backswing's skill enchantment, DEM-GS-H-5, 2026-12-19): a living
	// hostile striker of a melee blow, never a blow a cut brought back. Damage over time never reaches here.
	if (bCuttingAMeleeAttacker || !bWasMelee || !IsValid(Striker) || UCataclysmSkillEffects::IsDead(Striker))
	{
		return;
	}
	AActor* Self = Avatar();
	const float Share = CutsMeleeAttackersPercentWithRows();
	if (Share <= 0.0f || !Self || !UCataclysmTargeting::IsHostileTo(Striker, Self))
	{
		return;
	}
	const float Percent = ChargedDamagePercent(SecondsOfHoldSoFar()) * Share / 100.0f;
	{
		TGuardValue<bool> Cutting(bCuttingAMeleeAttacker, true);
		DrawItsOwnEffects(ECataclysmVisualMoment::Answers, Self->GetActorLocation(), Striker->GetActorLocation(), Striker);
		// NOT ONCE THE BODY FALLS WITH THE BLOW ITSELF, a tenth of a second before it: that would be cut off, and the arc is seen anyway.
		if (bHoldsAMovement)
		{
			MakeItsOwnMovement(ECataclysmMovementPart::Again);
		}
		HitTargets({Striker}, Percent);
	}
	++MeleeAttackersCut;
	LastCutPercent = Percent;
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' held on and cut %s for %.1f%%."), *SkillName, *GetNameSafe(Striker),
		   Percent);
}

const TCHAR* UCataclysmStrikeSkill::HoldCutsMeleeAttackersPercentStat = TEXT("hold_cuts_melee_attackers_percent");

float UCataclysmStrikeSkill::CutsMeleeAttackersPercentWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Backswing's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(HoldCutsMeleeAttackersPercentStat), SkillTags, 0.0f))
				: 0.0f;
}

const TCHAR* UCataclysmStrikeSkill::HoldWalkSpeedPercentStat = TEXT("hold_walk_speed_percent");

float UCataclysmStrikeSkill::WalksWhileHoldingPercent() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Clamp(Mine->StatForSkill(FName(HoldWalkSpeedPercentStat), SkillTags, 0.0f), 0.0f, 100.0f)
				: 0.0f;
}

// --------------------------------------------------------------------------
// Buried Fire -- the one Strike that leaves its weapon behind
// --------------------------------------------------------------------------

ACataclysmPlantedWeapon* UCataclysmStrikeSkill::PlantTheWeapon()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}

	// A PLANT WITH NO WINDOW IS REFUSED OUTRIGHT, AND THIS IS THE ONE GUARD HERE
	// THAT IS NOT TIDINESS. `GroundDuration` is how long the sword may be left,
	// so a row stating none would leave it standing until something else ended
	// the skill -- which is fighting unarmed for ever on a mistimed press, the
	// exact outcome the window's own reading was chosen to avoid. The generator
	// writes GroundDuration on every row that leaves ground, so reaching here
	// means the imported table is older than the sheet.
	//
	// BEFORE THE GROUND IS LEFT, so a refusal does not leave a patch burning with
	// no sword in it. The same reason the check for a sword already planted is
	// here rather than left to `Plant`.
	if (Params.GroundDuration <= 0.0f)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' leaves its weapon in the ground and states no "
				 "GroundDuration, so there would be no window to pull it free "
				 "in. Nothing was planted. Run "
				 "tools/generate_datatable_assets.py."),
			*SkillName);
		return nullptr;
	}

	if (ACataclysmPlantedWeapon::HeldBy(Self))
	{
		// `Plant` refuses this too and says so. Refused here as well so that no
		// patch of burning ground is left by a plant that then does not happen.
		return nullptr;
	}

	const FVector Where = Self->GetActorLocation();

	// THE BURNING GROUND IS LEFT FIRST, SO THE SWORD CAN BE HANDED THE PATCH IT
	// IS STANDING IN. "It burns everything within 4 meters and grows hotter every
	// second it stands": the burning is an ordinary `LeaveGroundAt` and the
	// growing hotter is the sword raising that patch's figure once a second.
	// Every other row that leaves ground leaves it and forgets it.
	ACataclysmGroundZone* Patch = LeaveGroundAt(Where);

	// WHAT IS IN THE GROUND, ASKED OF THE CHARACTER RATHER THAN ASSUMED. A test
	// caster has no weapon slots component and answers empty, which costs
	// nothing: the name is what the log and anything asking what a character left
	// behind reads, and no behaviour turns on it.
	FString WeaponType;
	if (const UCataclysmWeaponSlotsComponent* Slots =
			Self->FindComponentByClass<UCataclysmWeaponSlotsComponent>())
	{
		WeaponType = Slots->GetEquippedWeaponType();
	}

	ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::Plant(
		Self, Where, WeaponType, Patch, Params.MoreDamagePer);
	if (!Sword)
	{
		return nullptr;
	}

	// AND IT IS SEEN STANDING THERE (2026-12-23), hotter and with more fire round it every second.
	if (DrawsItsOwnEffects())
	{
		Sword->ShowAs(SkillTags, LooksAs(), TypeItsEffectsAreDrawnAs(), ScaledRadiusCm(), Params.GroundDuration);
	}

	// AND THE WINDOW STARTS. `GroundDuration` is the row's only ten and it is
	// both how long the fire burns and how long the sword may be left; see the
	// header. A row stating none was refused above.
	if (UWorld* World = Self->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			WindowTimer, this, &UCataclysmStrikeSkill::LetTheWindowClose,
			Params.GroundDuration, /*bLoop=*/false);
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' planted a weapon; it may be pulled free for %.1f seconds."),
		*SkillName, Params.GroundDuration);

	return Sword;
}

int32 UCataclysmStrikeSkill::PullTheWeaponFree()
{
	AActor* Self = Avatar();
	ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::HeldBy(Self);
	if (!Self || !Sword)
	{
		return 0;
	}

	// WHERE THE SWORD IS, NOT WHERE THE PLAYER IS. "Pull it free within 10
	// seconds to erupt": the eruption belongs to the sword, and walking away
	// before pressing again is a use of the skill rather than a mistake.
	const FVector Where = Sword->GetActorLocation();

	// THE SAME CONE EVERY OTHER STRIKE USES, CENTRED ON THE SWORD. The row states
	// `Angle=360`, so the direction decides nothing and the shape is a ring --
	// but reading the angle rather than assuming a sphere is what lets a later
	// row plant something that erupts in a wedge.
	// MEASURED TO AN ENEMY'S CENTRE, as before: the eruption's apex is where the weapon is planted, not the player's own
	// body, so the owner's ruling of 2026-12-09 for the player's reach does not reach it (the coordinating session's
	// ruling the same day; see `CataclysmStrikeSkillReach::StrikesFromThePlayersOwnBody`).
	FCataclysmStrikeReach Reach;
	Reach.Centre = Where;
	Reach.ReachCm = ScaledRadiusCm();
	Reach.Facing = AimDirection();
	Reach.Degrees = Params.AngleDegrees;
	const FVector Erupts = GatherBeforeTheStrike(Reach);
	Reach.Degrees = Erupts.Equals(Where) ? Reach.Degrees : 360.0f;
	TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInCone(
		GetWorld(), Self, Erupts, AimDirection(), ScaledRadiusCm(),
		Reach.Degrees, Params.MaxTargets);

	// AND, WITH `planted_weapon_recall_strikes_the_line`, EVERY ENEMY BETWEEN THE SWORD AND THE PLAYER: the sword comes
	// back to the hand through them (DEM-GS-S-2). Added to the same list, so the one blow below strikes each enemy once
	// whether it stands in the ring, on the line or both, and at the eruption's figure.
	if (RecallStrikesTheLineWithRows())
	{
		for (AActor* OnTheWay : UCataclysmTargeting::FindEnemiesInLine(
				 GetWorld(), Self, Where, Self->GetActorLocation(), LineWidthCm * 0.5f * AreaOfEffectMultiplier()))
		{
			Caught.AddUnique(OnTheWay);
		}
	}

	// AND EVERY ALLY INSIDE THE SAME CONE ROUND THE SWORD, WHEN A ROW STRIKES ALLIES WITH THIS SKILL. Ruled 2026-10-15
	// (R2, R3), as `SwingOnce` finds them.
	const TArray<AActor*> CaughtAllies = AreaShareOnAlliesPercent() <= 0.0f
		? TArray<AActor*>()
		: UCataclysmAreaShareOnAllies::AlliesInCone(
			GetWorld(), Self, Where, AimDirection(), ScaledRadiusCm(), Params.AngleDegrees);

	// `HitScaled` READS `ScalingSource=Second`, WHICH `ScalingUnits` ANSWERS BY
	// ASKING THE SWORD HOW LONG IT HAS STOOD. Done that way round rather than
	// passing the figure in, so that the eruption is sized by the same route
	// every other scaled blow in the project is sized by.
	//
	// BEFORE THE SWORD IS DESTROYED, WHICH `EndAbility` BELOW DOES. Asking
	// afterwards would find no sword and scale by nothing.
	//
	// AND AFTER THE WEAPON'S STATS ARE HANDED BACK. Issue #1166: while the sword stands the character's attack damage
	// is the unarmed base, and the eruption is the weapon's own blow. Without this line it would be priced as a punch.
	Sword->HandBack();
	// AND THE ALLIES IN THE SAME ATTACK, after the enemies, for their share. Ruled 2026-10-15.
	{
		FCataclysmAreaStrike RoundTheSword(*this, AreaFor(Erupts, ScaledRadiusCm(), Params.MaxTargets), -1.0f, Params.MaxTargets);
		RoundTheSword.Sweeps(AimDirection(), Reach.Degrees);
		Erupted = HitScaledSharingWithAllies(Caught, TArray<AActor*>(), CaughtAllies);
	}
	// AND THE ROW'S NAMED EFFECTS ON WHAT IT LANDED ON, as `SwingOnce` lays them after its blow. Issue #3098, ruled by the
	// coordinating session 2026-12-05: until then the eruption laid none. Buried Fire states none, so nothing it does
	// changes; a row stating `Effect=` on a planted weapon is now met.
	for (AActor* Target : Caught)
	{
		if (BlowLandedOn(Target))
		{
			ApplyNamedEffectsTo(Target);
		}
	}

	if (DrawsItsOwnEffects())
	{
		// AS STRONG AS IT STOOD LONG, and with a row that calls it back, the way it flies to the hand.
		DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, Where, Where);
		if (RecallStrikesTheLineWithRows())
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Way, Where, Self->GetActorLocation());
		}
		TArray<AActor*> Landed = Caught;
		Landed.RemoveAll([this](const AActor* One) { return !BlowLandedOn(One); });
		DrawOnTheStruck(Landed, Where);
		if (ItsBodyIsFree())
		{
			MakeItsOwnMovement(ECataclysmMovementPart::End);
		}
	}
	else
	{
		UCataclysmStrikeEffect::PlayAt(Self, Where, AimDirection(), UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()),
									   ScaledRadiusCm());
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' was pulled free after %.0f seconds and erupted on %d for "
			 "%.1f."),
		*SkillName, Sword->SecondsPlanted(), Caught.Num(), Erupted);

	// THE SWORD IS TAKEN OUT OF THE GROUND BY `EndAbility`, WHICH IS THE ONE
	// PLACE THAT DOES IT. See the header: every way this skill can stop has to
	// leave the character holding something, and there are four of them.
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);

	return Caught.Num();
}

void UCataclysmStrikeSkill::LetTheWindowClose()
{
	// NOTHING ERUPTS. See the header: this is the reading recorded on
	// 2026-09-02, and the sword coming back is the whole of what happens.
	if (const ACataclysmPlantedWeapon* Sword =
			ACataclysmPlantedWeapon::HeldBy(Avatar()))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' was left for its whole %.0f seconds, so the weapon came "
				 "back and nothing erupted."),
			*SkillName, Sword->SecondsPlanted());
	}

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

UCataclysmStrikeSkill* UCataclysmStrikeSkill::PlantingSkillOn(const AActor* Who)
{
	// NOT ONLY WHILE THE SWORD STANDS. The skill runs from the moment it is used,
	// and for the first part of that its swing has not connected: nothing is in
	// the ground yet, and a timer is waiting to plant it. Asking first whether a
	// sword is in the ground would miss exactly that part, and a player who died
	// in it would have the sword planted after the death. Issue #1535.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return nullptr;
	}

	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		// THE ROW THAT PLANTS, WHILE IT RUNS. `DisarmsUntilRecalled` is what
		// makes a Strike leave its weapon behind, and the skill stays active from
		// the moment it is used until the weapon comes back.
		UCataclysmStrikeSkill* Running =
			Cast<UCataclysmStrikeSkill>(Spec.GetPrimaryInstance());
		if (Running && Running->Params.bDisarmsUntilRecalled)
		{
			return Running;
		}
	}

	return nullptr;
}

void UCataclysmStrikeSkill::ReturnTheWeapon(const FString& Why)
{
	if (const ACataclysmPlantedWeapon* Sword =
			ACataclysmPlantedWeapon::HeldBy(Avatar()))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' was ended by %s after %.0f seconds, so the weapon came "
				 "back and nothing erupted. Its burning ground stays."),
			*SkillName, *Why, Sword->SecondsPlanted());
	}
	else
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' was ended by %s before its swing connected, so nothing "
				 "was planted."),
			*SkillName, *Why);
	}

	// CANCELLED RATHER THAN ENDED, as `BreakTheHold` does, so anything watching
	// for an interrupted skill agrees with what happened.
	//
	// ENDING IT AT ALL IS WHAT STOPS A SWING THAT HAS NOT CONNECTED YET.
	// `UGameplayAbility::EndAbility` clears every timer bound to the ability
	// while the console variable `AbilitySystem.ClearAbilityTimers` is on, which
	// it is by default, and the swing's timer is bound to it.
	// `UCataclysmSkillTemplate::EndAbility` clears that one again for a cancel.
	// A guard proof that ended the skill without cancelling it found the timer
	// cleared all the same. `EndAbility` takes a sword already in the ground out
	// of it either way.
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true,
			   /*bWasCancelled=*/true);
}

void UCataclysmStrikeSkill::InputPressed(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	// A SWING BEING HELD IGNORES EVERY PRESS, AND THAT IS THE SAME FACT AS THE
	// GUARD BELOW READ THE OTHER WAY ROUND. The input is bound to
	// `ETriggerEvent::Triggered`, so every frame the key stays down arrives
	// here; a hold is exactly the state of the key still being down. What ends
	// it is the release, the timer, or a break. Issue #1141.
	if (bHolding)
	{
		return;
	}

	// A PRESS ARRIVING WHILE THE KEY WAS NEVER LET GO is another frame of the
	// press that planted the sword, not a second press. Issue #1114 is the
	// incident that established this: the input is bound to
	// `ETriggerEvent::Triggered` and fires every frame the key is held.
	if (!bKeyReleasedSincePlanting)
	{
		return;
	}

	// AND A STRIKE THAT PLANTS NOTHING IGNORES THIS ENTIRELY. Every other Strike
	// in the game ends in the frame it swings, so it is never running when a key
	// press arrives; reaching here without a sword means one of them has a
	// duration and an interval and is still spinning, and a press during a spin
	// is not a second half of anything.
	if (!ACataclysmPlantedWeapon::HeldBy(ActorInfo ? ActorInfo->AvatarActor.Get()
												  : Avatar()))
	{
		return;
	}

	PullTheWeaponFree();
}

void UCataclysmStrikeSkill::InputReleased(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	// A SWING THAT IS BEING HELD GOES NOW, AND ONLY FOR A ROW THAT STATES A
	// FLOOR. Backswing: "release at any time: the swing lands for 190% weapon
	// damage at once." `MinDamagePercent` IS that floor, so a row without one
	// has no answer for being let go early -- The Whole Weight says "hold it for
	// 3 seconds" and names being killed as the only escape. Issue #1141.
	//
	// THE KEY COMING UP IS NOT AN INTERRUPTION FOR SUCH A ROW. It goes on
	// holding and `HoldTimer` finishes it, which is what its own text describes.
	if (bHolding)
	{
		if (Params.MinDamagePercent > 0.0f)
		{
			ReleaseTheSwing();
		}
		return;
	}

	// THE RELEASE PULLS NOTHING FREE. Buried Fire is not a hold-and-release
	// skill: the sword stays in the ground when the key comes up, which is what
	// "leave it there" means. What the release changes is that the next press is
	// a new press.
	bKeyReleasedSincePlanting = true;
}

void UCataclysmStrikeSkill::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	FCataclysmSkillVisuals::EndLasting(PointItStrikesFrom);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WindowTimer);

		// AND A HELD SWING LETS GO OF ITS TIMER TOO, WHICH IS WHAT MAKES "IF YOU
		// ARE KILLED DURING THE WIND-UP, NOTHING LANDS AT ALL" TRUE FOR EVERY
		// WAY OF DYING. `BreakTheHold` clears it on the paths that name
		// themselves; this covers the ones that do not -- an ability cancelled
		// from outside, the avatar being destroyed, the player being unpossessed
		// -- so no route out of a hold can leave a timer behind to swing on
		// behalf of somebody who is no longer there.
		World->GetTimerManager().ClearTimer(HoldTimer);

		// AND A SPIN STOPS SPINNING, BY NAME. Ruled 2026-10-08. `RepeatTimer`
		// makes the next swing of a spin and `FinishTimer` its last and heaviest
		// one, Pyroclasm's 300%; a spin cut short by a hit makes neither.
		//
		// THE ENGINE CLEARS THEM AS WELL, AND THIS DOES NOT LEAN ON THAT.
		// `UGameplayAbility::EndAbility` clears every timer bound to the ability
		// while the console variable `AbilitySystem.ClearAbilityTimers` is on,
		// which it is by default; `ReturnTheWeapon` above records a guard proof
		// that found as much. These two lines are what holds with it off.
		//
		// ON EVERY END AND NOT ONLY A CANCEL, as the two above are. An ordinary
		// end is `Finish`, called by `FinishTimer` itself after it has cleared
		// `RepeatTimer`, so there is nothing left for these to stop.
		World->GetTimerManager().ClearTimer(RepeatTimer);
		World->GetTimerManager().ClearTimer(FinishTimer);

		// AND NO DEATH LENGTHENS IT ANY MORE.
		if (UCataclysmCombatEvents* Events = SpinDeathHandle.IsValid() ? UCataclysmCombatEvents::In(World) : nullptr)
		{
			Events->OnDeath.Remove(SpinDeathHandle);
		}
		SpinDeathHandle.Reset();
	}
	if (bHolding)
	{
		StopHolding();
	}

	// AND A RING STILL TRAVELLING STOPS WITH THE USE, the caster's death among the ways it ends (judgement (c),
	// accepted 2026-12-14).
	StopTheRing();

	// AND SO DO HAULS STILL TO COME (`StrikeHaulsOneAtATimeSecondsStat`, 2026-12-19). Those already struck stay struck.
	StopTheHauls();

	// AND SO DOES A WAVE (`StrikeWaveMetresStat`, 2026-12-14).
	StopTheWave();

	// AND BOWLS STILL TO OPEN (`SlamOpensBowlsInALineStat`, 2026-12-19). The pits already open stay for their time.
	StopTheBowls();

	// THE ONE PLACE THE SWORD LEAVES THE GROUND. Four things end this skill --
	// the second press, the window closing, a cancel, and the character dying --
	// and all four have to leave the character holding something. Destroying the
	// actor is the whole of it: `ACataclysmPlantedWeapon::EndPlay` fills the
	// hands again and `HeldBy` stops finding it, which is what the refused skills
	// ask.
	//
	// THE DEATH IS `UCataclysmSkillEffects::MarkDead` CALLING `ReturnTheWeapon`,
	// AND UNTIL ISSUE #1535 NOTHING DID. This comment named a death that no code
	// handled: `MarkDead` broke only a swing being held, and the sword stayed in
	// the ground until its window closed. The project owner answered on
	// 2026-09-10 that the sword returns when its owner dies.
	//
	// THE BURNING GROUND IS NOT TOUCHED HERE. It is a separate actor with its own
	// lifespan, and the owner's same answer keeps it burning, which is the
	// design's rule that "a player's burning ground is not removed when the
	// player who left it dies".
	//
	// BEHIND THE ROW'S OWN FLAG, so that the other 21 Strike rows in the sheet do
	// not search the level for a sword every time they finish a swing. `HeldBy`
	// walks the world's actors, which is nothing at the rate a player presses a
	// key and is not nothing once per blow.
	if (Params.bDisarmsUntilRecalled)
	{
		if (ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::HeldBy(
				ActorInfo ? ActorInfo->AvatarActor.Get() : Avatar()))
		{
			Sword->Destroy();
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility,
					  bWasCancelled);
}

bool UCataclysmStrikeSkill::CanBeInterruptedByAHit() const
{
	// A SWORD STANDING IN THE GROUND IS NOT A SKILL BEING USED. See the header.
	// Behind the row's own flag, for the reason `EndAbility` gives: `HeldBy`
	// walks the level's actors, and only one row in the sheet plants anything.
	if (Params.bDisarmsUntilRecalled && ACataclysmPlantedWeapon::HeldBy(Avatar()))
	{
		return false;
	}

	// NOR A USE WHOSE RING IS ALREADY OUT (`StrikeRollsOutAsARingStat`, 2026-12-14), NOR ONE WHOSE WAVE IS
	// (`StrikeWaveMetresStat`, 2026-12-14), NOR ONE WHOSE BOWLS ARE OPENING (`SlamOpensBowlsInALineStat`, 2026-12-19),
	// NOR ONE HAULING ITS CATCH (`StrikeHaulsOneAtATimeSecondsStat`, 2026-12-19), NOR A SPIN LEFT AS A STORM ONCE IT HAS
	// LET ITS USER GO (`StrikeSpinLeftWhereCastStat`, 2026-12-19).
	//
	// NOR A TRAP'S OR A GADGET'S COPY, which the one who is hit is not using: a trap's runs to its end (2026-12-23).
	if (bRingTravelling || bWaveTravelling || bBowlsOpening || bHauling || bStormLetItsUserGo || bFreeRepeatHasOrigin)
	{
		return false;
	}

	return Super::CanBeInterruptedByAHit();
}

// ==========================================================================
// Projectile -- Emberhurl, Blood Pyre, Infernal Lance
// ==========================================================================

const TCHAR* UCataclysmProjectileSkill::TetherMostEnemiesStat = TEXT("tether_most_enemies");

int32 UCataclysmProjectileSkill::TetherMostEnemies() const
{
	// `GetCurrentActorInfo`, which does not ensure on a skill no character holds, as `ScaledRangeCm` asks.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;

	// ASKED WITH THE SKILL'S OWN TAGS, so the row reaches Tether and no other skill. THE LARGEST ROW AND NOT THEIR SUM: each
	// states how many are bound in all.
	const float Stated = Mine ? Mine->LargestOfItsRows(FName(TetherMostEnemiesStat), SkillTags) : 0.0f;
	return FMath::Max(Params.TetherTargets, FMath::RoundToInt(Stated));
}

ACataclysmTether* UCataclysmProjectileSkill::BindTether(AActor* Caster)
{
	Tethered = nullptr;
	TethersBound.Reset();

	if (Params.TetherTargets < 2 || Params.TetherLengthCm <= 0.0f
		|| Params.TetherDuration <= 0.0f || !IsValid(Caster))
	{
		// Every projectile in the game but Tether. It costs three comparisons.
		return nullptr;
	}

	// THE NEAREST ONES WITHIN THE SKILL'S RANGE. `FindEnemiesInSphere` answers
	// nearest first, and "two enemies within 12 meters" does not say which two.
	//
	// `RangeCm` AND NOT `ScaledRadiusCm`. The radius of this skill is how wide
	// its bolt is -- and, now, how close something must come to the line to be
	// burned by it -- while the range is how far the whip is thrown. Asking the
	// wrong one would look for two enemies inside a metre and a half.
	//
	// WITHIN THAT RANGE OF WHERE THE USE IS CAST, which is the caster's own place unless a free start was given
	// another. Ruled 2026-10-14; see `CastOrigin`.
	//
	// AND AS MANY AS A ROW SAYS, IF ONE DOES (Tether's skill enchantment, DEM-WHP-S-2, 2026-12-21). See
	// `TetherMostEnemiesStat`. The row's own two are still what it takes to bind anything.
	TArray<AActor*> Found = UCataclysmTargeting::FindEnemiesInSphere(
		GetWorld(), Caster, CastOrigin(), ScaledRangeCm(),
		TetherMostEnemies());

	if (Found.Num() < Params.TetherTargets)
	{
		// A Tether thrown at a lone enemy has nothing to tie it to. Not a
		// failure: the bolt still flies and still sets alight what it touches.
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' needed %d enemies to bind and found %d, so it bound "
				 "nothing."),
			*SkillName, Params.TetherTargets, Found.Num());
		return nullptr;
	}

	// ONE LINE BETWEEN EACH PAIR FOUND, which is one line for the two every Tether binds without a row.
	// AND THIS SKILL, which every burn the line lays names and is priced with. Issue #1585, ruled 2026-11-01.
	for (int32 One = 0; One < Found.Num(); ++One)
	{
		for (int32 Other = One + 1; Other < Found.Num(); ++Other)
		{
			if (ACataclysmTether* Line = ACataclysmTether::Bind(Caster, {Found[One], Found[Other]}, Params.TetherLengthCm,
																Params.TetherDuration, ScaledRadiusCm(),
																/*BoundBy=*/this))
			{
				TethersBound.Add(Line);
				Tethered = Tethered ? Tethered.Get() : Line;
			}
		}
	}
	return Tethered;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileBouncesStat = TEXT("projectile_bounces");
const TCHAR* UCataclysmProjectileSkill::ProjectilePierceAllStat = TEXT("projectile_pierce_all");

int32 UCataclysmProjectileSkill::BouncesWithRows() const
{
	// `GetCurrentActorInfo`, which does not ensure on a skill no character holds, as `ScaledRangeCm` asks.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;

	// ASKED WITH THE SKILL'S TAGS, so a row restricted to projectile skills reaches only those. ROUNDED, as
	// `SkillChargesMaximum` rounds its bonus: the row states whole ricochets and a roll lands on one. NEVER
	// BELOW NOUGHT, so no row can take away a bounce the skill states.
	const float Added = Mine
		? Mine->StatForSkill(FName(ProjectileBouncesStat), SkillTags, 0.0f)
		: 0.0f;
	return Params.Bounces + FMath::Max(0, FMath::RoundToInt(Added));
}

int32 UCataclysmProjectileSkill::PierceWithRows() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;

	// NOT A SHOT THAT A ROW MAKES HANG BEFORE IT BURSTS, OR PULL TO WHERE IT BURSTS (Dark Star's two skill enchantments, ruled
	// by the coordinating session 2026-12-23): a shot that pierces neither hangs nor bursts, so the general row would leave
	// the player's own row for this skill doing nothing.
	if (FromWornRows(HangsBeforeItBurstsSecondsStat) > 0.0f || FromWornRows(PullsToWhereItBurstsStat) > 0.0f)
	{
		return Params.Pierce;
	}

	// A FLAG, ASKED WITH THE SKILL'S TAGS, so a row restricted to spells reaches spells and nothing else. Above
	// nought, the skill pierces all: the count the designed piercing skills state, unless it states more.
	const float All = Mine
		? Mine->StatForSkill(FName(ProjectilePierceAllStat), SkillTags, 0.0f)
		: 0.0f;
	return All > 0.0f ? FMath::Max(Params.Pierce, PierceAllCount) : Params.Pierce;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileCountStat = TEXT("projectile_count");

int32 UCataclysmProjectileSkill::ExtraProjectilesWithRows() const
{
	// `GetCurrentActorInfo`, for the reason `BouncesWithRows` gives.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;

	// ASKED WITH THE SKILL'S TAGS AND ROUNDED, as `BouncesWithRows` asks and rounds: the row states whole
	// projectiles and a roll lands on one. NEVER BELOW NOUGHT, so no row can take away the one the skill fires.
	const float Added = Mine
		? Mine->StatForSkill(FName(ProjectileCountStat), SkillTags, 0.0f)
		: 0.0f;
	// AND SOUL BARRAGE'S, ONE FOR EACH WHOLE 10 FERVOUR THIS USE SPENT (the Soul Collector tree's slice 7, 2026-12-20):
	// 17.5 spent adds one. Every throw of a rack carries them, as it carries the rows' (issue #3098).
	const int32 Bought = FMath::FloorToInt(SoulBarrageSpentThisUse / FervourPerSoulBarrageProjectile + KINDA_SMALL_NUMBER);
	return FMath::Max(0, FMath::RoundToInt(Added)) + FMath::Max(0, Bought);
}

bool UCataclysmProjectileSkill::SoulBarrageReaches() const
{
	// THE SAME TEST `ProjectilesOfOneUse` AND `ProjectilesOfOneThrow` MAKE before they add a projectile.
	return ScaledProjectileSpeed() > 0.0f || (ThrowsRepeatedly() && Params.ScatterRadiusCm > 0.0f);
}

namespace CataclysmProjectileSkillSplit
{
	/** The largest of the user's rows on `Stat`, with the skill's tags; nought for a skill no character holds. */
	float LargestRowOf(const UCataclysmProjectileSkill& Skill, const TCHAR* Stat, const FGameplayTagContainer& Tags)
	{
		const FGameplayAbilityActorInfo* Info = Skill.GetCurrentActorInfo();
		const UCataclysmAbilitySystemComponent* Mine = Info
			? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
			: nullptr;
		return Mine ? Mine->LargestOfItsRows(FName(Stat), Tags) : 0.0f;
	}
}

int32 UCataclysmProjectileSkill::SplitHostsWithRows() const
{
	return FMath::Max(1, FMath::RoundToInt(
		CataclysmProjectileSkillSplit::LargestRowOf(*this, UCataclysmBuriedWeapon::SplitHostsStat, SkillTags)));
}

float UCataclysmProjectileSkill::SplitLessPercentWithRows() const
{
	return FMath::Clamp(
		CataclysmProjectileSkillSplit::LargestRowOf(*this, UCataclysmBuriedWeapon::SplitLessPercentStat, SkillTags),
		0.0f, 100.0f);
}

int32 UCataclysmProjectileSkill::MostBuriedAtOnceWithRows() const
{
	return FMath::Max(0, FMath::RoundToInt(
		CataclysmProjectileSkillSplit::LargestRowOf(*this, UCataclysmBuriedWeapon::MostAtOnceStat, SkillTags)));
}

const TCHAR* UCataclysmProjectileSkill::ProjectileCastThroughCommandedStat = TEXT("projectile_cast_through_commanded");

bool UCataclysmProjectileSkill::CastsThroughCommandedWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Compel's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(ProjectileCastThroughCommandedStat), SkillTags, 0.0f) > 0.0f;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileFiredFromAGadgetStat = TEXT("projectile_fired_from_a_gadget");

bool UCataclysmProjectileSkill::FiredFromAGadgetWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Armor Piercing Bolt's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(ProjectileFiredFromAGadgetStat), SkillTags, 0.0f) > 0.0f;
}

AActor* UCataclysmProjectileSkill::CommandedToCastThrough() const
{
	const AActor* Self = Avatar();
	if (!Self || bFreeRepeat || bFreeRepeatHasOrigin)
	{
		return nullptr;
	}
	// ANY CREATURE COMMANDED FOR A ROW OF `ProjectileCastThroughCommandedStat`, AND A GADGET ALONE FOR ONE OF
	// `ProjectileFiredFromAGadgetStat` (2026-12-21).
	const bool bThroughAnyCreature = CastsThroughCommandedWithRows();
	if (!bThroughAnyCreature && !FiredFromAGadgetWithRows())
	{
		return nullptr;
	}

	// THE ONE NEAREST THE AIM, as Grave Swap chooses its partner (`ChooseGraveSwapPartner`): every living creature the
	// player commands, at any distance. The aim as the player pointed it, which reads no cast origin.
	const FVector Aim = AimPointAsAimed();
	AActor* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(Self))
	{
		const ACataclysmMinion* Machine = bThroughAnyCreature ? nullptr : Cast<ACataclysmMinion>(Each);
		if (!bThroughAnyCreature && !(Machine && Machine->IsGadget()))
		{
			continue;
		}
		const double Cm = FVector::DistSquared2D(Each->GetActorLocation(), Aim);
		if (Cm < NearestCm)
		{
			NearestCm = Cm;
			Nearest = Each;
		}
	}
	return Nearest;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileSoulReturnsStat = TEXT("projectile_soul_returns");

bool UCataclysmProjectileSkill::SoulReturnsWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Hungering Soul's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(ProjectileSoulReturnsStat), SkillTags, 0.0f) > 0.0f;
}

int32 UCataclysmProjectileSkill::ProjectilesOfOneUse() const
{
	// A RACK'S COUNT IS ITS OWN, AND A BEAM PUTS NOTHING IN THE AIR. Ruled 2026-10-12. Butcher's Bill throws its
	// thirty one at a time on a timer. A skill that states no speed is resolved at once by `Land`, with no actor.
	if (ThrowsRepeatedly() || ScaledProjectileSpeed() <= 0.0f)
	{
		return 1;
	}
	return 1 + ExtraProjectilesWithRows();
}

int32 UCataclysmProjectileSkill::ProjectilesOfOneThrow() const
{
	if (!ThrowsRepeatedly())
	{
		return ProjectilesOfOneUse();
	}
	// EACH THROW OF A RACK IS FANNED AS A SINGLE THROW'S USE IS. Issue #3098, ruled by the coordinating session
	// 2026-12-05 under the owner's rule that "Things need to be able to be combined": the projectiles a row adds reach a
	// rack too. A rack that puts nothing in the air and scatters over no area still throws one.
	if (ScaledProjectileSpeed() <= 0.0f && Params.ScatterRadiusCm <= 0.0f)
	{
		return 1;
	}
	return 1 + ExtraProjectilesWithRows();
}

float UCataclysmProjectileSkill::FanDegreesFor(int32 Index, int32 Total)
{
	// CENTRED: the first is half the whole spread to one side, and each next one is one step further round.
	return (static_cast<float>(Index) - static_cast<float>(Total - 1) * 0.5f) * FanDegreesBetweenProjectiles;
}

FVector UCataclysmProjectileSkill::FanAim(const FVector& From, const FVector& To, float Degrees)
{
	if (Degrees == 0.0f)
	{
		// The aim itself, bit for bit, so a use of one projectile is aimed exactly where it was before this.
		return To;
	}

	// ON THE GROUND PLANE, AS A PROJECTILE'S FLIGHT IS: `ACataclysmProjectile::Fire` flattens the same difference.
	const FVector Flat(To.X - From.X, To.Y - From.Y, 0.0);
	const FVector Turned = Flat.RotateAngleAxis(Degrees, FVector::UpVector);
	return FVector(From.X + Turned.X, From.Y + Turned.Y, To.Z);
}

FVector UCataclysmProjectileSkill::FullRangeDirectionAtRelease(const FVector& PressOrigin, const FVector& Aimed,
																const FVector& PressDirection, const FVector& ReleaseOrigin)
{
	// ON THE GROUND PLANE, AS A PROJECTILE'S FLIGHT IS.
	FVector Pressed(PressDirection.X, PressDirection.Y, 0.0);
	Pressed = Pressed.IsNearlyZero() ? FVector::ForwardVector : Pressed.GetSafeNormal();
	const FVector FromPress(Aimed.X - PressOrigin.X, Aimed.Y - PressOrigin.Y, 0.0);
	const FVector FromRelease(Aimed.X - ReleaseOrigin.X, Aimed.Y - ReleaseOrigin.Y, 0.0);

	// (i) A REAL AIM: the point was at least `MinimumAimLeadCm` from the caster at the press. Not so for a cursor at the
	// character's feet, nor for a cursor off the floor or a caster with no cursor, whose aimed point is its own place.
	const bool bAimedAPoint = FromPress.SizeSquared() >= FMath::Square(MinimumAimLeadCm);
	// (ii) STILL AHEAD: at least that far in front of where the shot leaves, along the direction chosen at the press.
	// Not so once the character has walked up to the point or past it during the wind-up.
	const bool bPointIsAhead = FVector::DotProduct(FromRelease, Pressed) >= MinimumAimLeadCm;

	if (!bAimedAPoint || !bPointIsAhead)
	{
		return Pressed;
	}
	// (ii) puts the point at least `MinimumAimLeadCm` away, so the line has a direction.
	return FromRelease.GetSafeNormal();
}

const TCHAR* UCataclysmProjectileSkill::ProjectileSplitCountStat = TEXT("projectile_split_count");
const TCHAR* UCataclysmProjectileSkill::ProjectileSplintersAtEndStat = TEXT("projectile_splinters_at_end");
const TCHAR* UCataclysmProjectileSkill::ProjectileSplinterDamageStat = TEXT("projectile_splinter_damage");

int32 UCataclysmProjectileSkill::SplintersWithRows() const
{
	// Asked as `SplitsWithRows` asks.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Rolled = Mine ? Mine->StatForSkill(FName(ProjectileSplintersAtEndStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0, FMath::RoundToInt(Rolled));
}

const TCHAR* UCataclysmProjectileSkill::ProjectileBreakBouncesStat = TEXT("projectile_break_bounces");
const TCHAR* UCataclysmProjectileSkill::ProjectileBreakBounceMetresStat = TEXT("projectile_break_bounce_metres");

int32 UCataclysmProjectileSkill::BreakBouncesWithRows() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Rolled = Mine ? Mine->StatForSkill(FName(ProjectileBreakBouncesStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0, FMath::RoundToInt(Rolled));
}

const TCHAR* UCataclysmProjectileSkill::HangsBeforeItBurstsSecondsStat = TEXT("hangs_before_it_bursts_seconds");

float UCataclysmProjectileSkill::BreakBounceCmWithRows() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return FMath::Max(0.0f, Mine ? Mine->StatForSkill(FName(ProjectileBreakBounceMetresStat), SkillTags, 0.0f) : 0.0f)
		* 100.0f;
}

float UCataclysmProjectileSkill::SplinterDamageWithRows() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return FMath::Max(0.0f, Mine ? Mine->StatForSkill(FName(ProjectileSplinterDamageStat), SkillTags, 100.0f) : 100.0f);
}

int32 UCataclysmProjectileSkill::SplitsWithRows() const
{
	// `GetCurrentActorInfo`, which does not ensure on a skill no character holds, as `BouncesWithRows` asks. ASKED WITH
	// THE SKILL'S TAGS, so a row scoped to Skirmish's tags reaches Skirmish alone. ROUNDED, as a ricochet is.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Rolled = Mine ? Mine->StatForSkill(FName(ProjectileSplitCountStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0, FMath::RoundToInt(Rolled));
}

const TCHAR* UCataclysmProjectileSkill::ProjectileOrbitMetresStat = TEXT("projectile_orbit_metres");
const TCHAR* UCataclysmProjectileSkill::ProjectileOrbitSecondsStat = TEXT("projectile_orbit_seconds");
const TCHAR* UCataclysmProjectileSkill::ProjectileOrbitSecondsPerTurnStat = TEXT("projectile_orbit_seconds_per_turn");

float UCataclysmProjectileSkill::OrbitCm() const
{
	// ASKED AS `SplitsWithRows` ASKS: with the skill's tags, nought with no row or no user, never below nought.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileOrbitMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

float UCataclysmProjectileSkill::OrbitSeconds() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileOrbitSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

float UCataclysmProjectileSkill::OrbitSecondsPerTurn() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileOrbitSecondsPerTurnStat), SkillTags, 0.0f))
				: 0.0f;
}

bool UCataclysmProjectileSkill::Circles() const
{
	return OrbitCm() > 0.0f && OrbitSeconds() > 0.0f && OrbitSecondsPerTurn() > 0.0f;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileSkipsStat = TEXT("projectile_skips");
const TCHAR* UCataclysmProjectileSkill::ProjectileSkipMetresStat = TEXT("projectile_skip_metres");
const TCHAR* UCataclysmProjectileSkill::ProjectileSkipRadiusMetresStat = TEXT("projectile_skip_radius_metres");

int32 UCataclysmProjectileSkill::SkipLandingsWithRows() const
{
	// ASKED AS `OrbitCm` ASKS: with the skill's tags, nought with no row or no user, never below nought.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0, FMath::FloorToInt(Mine->StatForSkill(FName(ProjectileSkipsStat), SkillTags, 0.0f))) : 0;
}

float UCataclysmProjectileSkill::SkipCm() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileSkipMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

float UCataclysmProjectileSkill::SkipRadiusCm() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	// AS WIDE AS THE SKILL'S AREA OF EFFECT MAKES IT, as every other circle a skill strikes (2026-12-23).
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileSkipRadiusMetresStat), SkillTags, 0.0f)) * 100.0f
					  * AreaOfEffectMultiplier()
				: 0.0f;
}

bool UCataclysmProjectileSkill::Skips() const
{
	return SkipLandingsWithRows() > 0 && SkipCm() > 0.0f && SkipRadiusCm() > 0.0f;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileSeeksCursedMetresStat = TEXT("projectile_seeks_cursed_metres");

const TCHAR* UCataclysmProjectileSkill::ProjectileSeeksUnsplinteredStat = TEXT("projectile_seeks_unsplintered");
const TCHAR* UCataclysmProjectileSkill::ProjectileFliesOnAfterAKillMetresStat =
	TEXT("projectile_flies_on_after_a_kill_metres");

float UCataclysmProjectileSkill::SeeksCursedWithRowsCm() const
{
	// ASKED AS `SplitsWithRows` ASKS, with the skill's tags, so a row scoped to Malefice's reaches Malefice alone.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(ProjectileSeeksCursedMetresStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Metres) * 100.0f;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileReturnDamagePercentStat = TEXT("projectile_return_damage_percent");

float UCataclysmProjectileSkill::ReturnDamagePercentWithRows() const
{
	// ASKED AS `SeeksCursedWithRowsCm` ASKS, with the skill's tags, so a row scoped to Thrown Axe's reaches Thrown Axe
	// alone.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Percent =
		Mine ? Mine->StatForSkill(FName(ProjectileReturnDamagePercentStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Percent);
}

const TCHAR* UCataclysmProjectileSkill::ProjectileLandsAtAimStat = TEXT("projectile_lands_at_aim");

bool UCataclysmProjectileSkill::LandsAtAimWithRows() const
{
	// ASKED WITH THE SKILL'S TAGS, so a row scoped to Spinning Axe's reaches Spinning Axe alone. Given at above nought.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(ProjectileLandsAtAimStat), SkillTags, 0.0f) > 0.0f;
}

bool UCataclysmProjectileSkill::FliesItsWholeRangeWithRows() const
{
	return Params.FliesItsWholeRange() && !LandsAtAimWithRows();
}

const TCHAR* UCataclysmProjectileSkill::ProjectileLandsWhereCastAfterSecondsStat =
	TEXT("projectile_lands_where_cast_after_seconds");

float UCataclysmProjectileSkill::LandsWhereCastAfterSecondsWithRows() const
{
	// ASKED WITH THE SKILL'S TAGS, so a row scoped to Artillery Strike's reaches Artillery Strike alone.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Seconds =
		Mine ? Mine->StatForSkill(FName(ProjectileLandsWhereCastAfterSecondsStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Seconds);
}

const TCHAR* UCataclysmProjectileSkill::ThrowDoesNotDisarmStat = TEXT("throw_does_not_disarm");

bool UCataclysmProjectileSkill::ThrowDoesNotDisarmWithRows() const
{
	// ASKED WITH THE SKILL'S TAGS, so a row scoped to Sundering Throw's reaches Sundering Throw alone. Given above nought.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(ThrowDoesNotDisarmStat), SkillTags, 0.0f) > 0.0f;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileMoreDamagePerEnemyPiercedStat =
	TEXT("projectile_more_damage_per_enemy_pierced");

float UCataclysmProjectileSkill::MoreDamagePerEnemyPiercedWithRows() const
{
	// ASKED AS `ReturnDamagePercentWithRows` ASKS, with the skill's tags, so a row scoped to Skewer's reaches Skewer alone.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Percent =
		Mine ? Mine->StatForSkill(FName(ProjectileMoreDamagePerEnemyPiercedStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Percent);
}

const TCHAR* UCataclysmProjectileSkill::ProjectileRingAtOnceStat = TEXT("projectile_ring_at_once");

bool UCataclysmProjectileSkill::RingsAtOnce() const
{
	// A RACK OF SHOTS IN THE AIR AT ENEMIES. A scattered rack throws at a marked area and a rack with no speed lands at
	// once, so neither has a flight to send round a ring.
	if (!ThrowsRepeatedly() || ScaledProjectileSpeed() <= 0.0f || Params.ScatterRadiusCm > 0.0f)
	{
		return false;
	}
	// ASKED AS `ReturnDamagePercentWithRows` ASKS, with the skill's tags, so a row scoped to the Death Wand's special slot
	// reaches Restless Spirits alone.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(ProjectileRingAtOnceStat), SkillTags, 0.0f) > 0.0f;
}

int32 UCataclysmProjectileSkill::ProjectilesOfTheRing() const
{
	// THE ROW'S COUNT, as `shape_count` has changed it (`Params` is rebuilt for the use), TIMES ONE THROW'S PROJECTILES,
	// which a projectile-count row raises: every shot the rack would have thrown. What kills add to a rack (None Spared,
	// DTH-XB-U-1) is not counted, because nothing has died before the ring is loosed.
	return FMath::Max(1, Params.Count) * FMath::Max(1, ProjectilesOfOneThrow());
}

float UCataclysmProjectileSkill::RingDegreesFor(int32 Index, int32 Total)
{
	return Total > 1 ? 360.0f * static_cast<float>(Index) / static_cast<float>(Total) : 0.0f;
}

float UCataclysmProjectileSkill::SplitDegreesFor(int32 Index, int32 Total)
{
	if (Total <= 1)
	{
		return 0.0f;
	}
	return -0.5f * SplitSpreadDegrees
		+ SplitSpreadDegrees * static_cast<float>(Index) / static_cast<float>(Total - 1);
}

ACataclysmProjectile* UCataclysmProjectileSkill::FireOneOfTheUse(
	AActor* Caster, const FVector& From, const FVector& To, float FlightSeconds)
{
	// THE SKILL'S OWN FIGURES. Its critical strike chance and what it just cost go with the shot, because a projectile
	// lands after this ability has ended (issues #657 and #983).
	ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
		Caster, From, To, ScaledRadiusCm(), ScaledProjectileSpeed(), PierceWithRows(), Params.bReturns,
		GetDamagePercent(), SkillTags, Params.bBurns,
		/*InBodyMesh=*/nullptr, FlightSeconds,
		CritChancePercent, LastHealthCostPercentOfMaximum, /*InFiringSkill=*/this);
	if (!Shot)
	{
		// No speed, or nowhere to fly, or the world refused to spawn it. The caller answers each.
		return nullptr;
	}

	// WHERE ITS USE WAS CAST FROM, for whether a contact is from behind (ruled 2026-10-14). WHO IT WAS CAST BY, which
	// outlives the use: a skill gadget's shot is its own when it lands (stack 2). AND THE USE'S RECORD OF THE FERVOUR PAID
	// FOR ENEMIES HIT (issue #2885, N19).
	Shot->bStrikesFromAPoint = StartsElsewhere();
	Shot->StrikesFromPoint = From;
	Shot->CastBy = FreeRepeatCastBy;
	Shot->StartedFrom = StartsFrom.Body;
	Shot->HitFervourStatedInItsUse = HitFervourOfThisUse;

	// AND COLLAPSING STAR'S ONE PULL OF THE USE GOES WITH ITS FIRST SHOT, which makes it where it bursts (2026-12-22).
	Shot->bMakesTheCollapse = Shot->bStrikesAnArea && bCollapseIsDue;
	bCollapseIsDue = bCollapseIsDue && !Shot->bMakesTheCollapse;

	// ITS GLANCES, stated or added by a row (ruled 2026-10-07).
	LetItGlance(Shot);

	// AND THE WEAPON IT THROWS, for a skill that throws one (the owner, 2026-12-09): the first shot, each of a fan, each
	// axe of a rack and each split sword alike.
	DrawTheThrownWeapon(Shot);
	// BOTH KINDS BELOW BEGIN WITHOUT STRENGTH, but for the later axes of a rack held on.
	const TArray<TWeakObjectPtr<UObject>> OnIt = FCataclysmSkillVisuals::BeginFlight(
		Avatar(), *Shot, LooksAs(), TypeItsEffectsAreDrawnAs(), Shot->BodyRadiusCm, CastingDevice() != nullptr,
		ThrowsRepeatedly() || PierceWithRows() > 0 ? 0.0f : 1.0f);
	if (ThrowsRepeatedly())
	{
		// HOTTER THE LONGER A RACK IS HELD that an enchantment lets go on, and as they are made for every other.
		FCataclysmSkillVisuals::SetStrength(
			OnIt, bHeldRackThisUse ? FCataclysmSkillVisuals::StrengthOfACount(ThrowsMade, HeldThrowsHalfAsHot) : 0.0f);
	}
	else if (PierceWithRows() > 0)
	{
		// ITS TAIL GROWS WITH EACH ONE IT RUNS THROUGH, where a row makes each of those blows heavier than the last.
		FCataclysmSkillVisuals::SetStrength(OnIt, 0.0f);
		Shot->FlightLooks = OnIt;
	}

	// OR THE MODEL ITS LOB IS DRAWN AS, for the skills that have one (falling projectiles, part 3 of 3): Catapult
	// Stone's boulder, Artillery Strike's arrow, Bile Flask's bottle. None of them throws its weapon.
	if (const FCataclysmShotModel* Model = FCataclysmShotModels::ForSkillRow(SkillRow))
	{
		FCataclysmShotModels::Draw(Shot, *Model);
	}

	// AND ITS SPLIT, when a row gives one (2026-12-09). `FireTheSplit` hears it where it stops.
	Shot->SplitsInto = SplitsWithRows();
	// AND ITS SPLINTERS, when a row gives them (DTH-STF-H-3, 2026-12-14), heard by the same `FireTheSplit`.
	Shot->SplintersAtEndInto = SplintersWithRows();
	Shot->SplinterDamagePercent = SplinterDamageWithRows();
	// AND ITS BOUNCES FROM WHERE IT BREAKS, when a row gives them (DTH-FST-S-2, 2026-12-14).
	Shot->BreakBounces = BreakBouncesWithRows();
	Shot->BreakBounceCm = BreakBounceCmWithRows();
	// AND ITS HANG BEFORE IT BURSTS, when a row gives one (Dark Star, VOI-GS-S-2, 2026-12-23).
	Shot->HangsForSeconds = FromWornRows(HangsBeforeItBurstsSecondsStat);
	Shot->HangDrawsWithinCm = AreaFromWornRowsCm(HoleDrawsWithinMetresStat);
	Shot->HangDrawsCmPerSecond = FromWornRows(HoleDrawsMetresPerSecondStat) * 100.0f;
	// AND THE PULL OF ITS BURST WITH IT, since the skill may be gone when it bursts: a change of weapon takes every skill back.
	if (Shot->HangsForSeconds > 0.0f && ForcedMovementNames(TEXT("Pull")))
	{
		Shot->ItsOwnPullCm = Params.ForcedMovementDistanceCm;
		if (bFreeRepeatHasOrigin)
		{
			Shot->ItsOwnPullGoesTo = CastOrigin();
		}
	}
	if (Shot->SplitsInto > 0 || Shot->SplintersAtEndInto > 0 || Shot->BreakBounces > 0)
	{
		Shot->OnSplit.AddUObject(this, &UCataclysmProjectileSkill::FireTheSplit);
	}

	// AND ITS SEEK, when a row gives one (DEM-WND-H-6, 2026-12-09). A split sword is given it too and never uses it: it
	// is a split sword (`ACataclysmProjectile::StillSeeks`, ruled C2).
	Shot->SeeksCursedWithinCm = SeeksCursedWithRowsCm();
	// AND THE TWO OF THE VOID'S (Null Bolt and Shard Rain, 2026-12-23).
	Shot->bSeeksUnsplintered = FromWornRows(ProjectileSeeksUnsplinteredStat) > 0.0f;
	Shot->FliesOnAfterAKillCm = FromWornRows(ProjectileFliesOnAfterAKillMetresStat) * 100.0f;

	// AND THE SHARE IT STRIKES FOR ON ITS WAY BACK, when a row gives one (WAR-AXE-S-1, 2026-12-12). Read only by a shot
	// that returns.
	Shot->ReturnDamagePercent = ReturnDamagePercentWithRows();

	// AND THE MORE IT DEALS FOR EACH ENEMY IT HAS RUN THROUGH, when a row gives it (DEM-SPR-S-1, 2026-12-14), and what the
	// skill's own row states, `MoreDamagePer` beside `ScalingSource=Pierced` (the Void Spear's Lance of Nothing,
	// 2026-12-21), the two added.
	Shot->MoreDamagePerEnemyPiercedPercent = MoreDamagePerEnemyPiercedWithRows()
		+ (UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Pierced"))
			   ? FMath::Max(0.0f, Params.MoreDamagePer)
			   : 0.0f);

	// AND THE ONE ENEMY IT HOOKS, when a row makes it hook the farthest (DTH-WHP-S-7, 2026-12-12). None in the cone
	// leaves the shot as it was.
	if (HooksFurthestWithRows())
	{
		Shot->StrikeOnly(EnemyToHook(From, To));
	}

	// AND ITS GLANCES BETWEEN THE FIRST TWO IT STRIKES, when a row says so (DEM-AXE-H-3, 2026-12-12).
	Shot->bGlancesBetweenFirstTwo = GlancesBetweenFirstTwoWithRows();

	// AND THE SHOT CARRIES ITS CASTER, WHEN A ROW SAYS SO, and then does not come back (Emberhurl's skill enchantment,
	// DEM-GAX-S-1, 2026-12-14). One carrying shot at a time. See `ProjectileCarriesYouStat`.
	const ACataclysmProjectile* StillCarrying = CarryingShot.Get();
	if (Caster && !bFreeRepeatHasOrigin && !(StillCarrying && StillCarrying->IsCarryingItsFirer())
		&& CarriesYouWithRows())
	{
		Shot->CarryItsFirer(Caster);
		// AND THE FLOOR BURNS UNDER THE FEET IT DRAGS, until it sets the user down.
		Shot->CarriedLooks = FCataclysmSkillVisuals::BeginLasting(Caster, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Carried);
		CarryingShot = Shot;
	}
	return Shot;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileHooksFurthestStat = TEXT("projectile_hooks_furthest");
const TCHAR* UCataclysmProjectileSkill::ProjectileDragsFirstWithinMetresStat = TEXT("projectile_drags_first_within_metres");

bool UCataclysmProjectileSkill::HooksFurthestWithRows() const
{
	// ASKED AS `SeeksCursedWithRowsCm` ASKS, with the skill's tags.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(ProjectileHooksFurthestStat), SkillTags, 0.0f) > 0.0f;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileSwungAroundMetresStat = TEXT("projectile_swung_around_metres");

float UCataclysmProjectileSkill::SwungAroundCm() const
{
	// ASKED AS `HooksFurthestWithRows` ASKS, with the skill's tags.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(ProjectileSwungAroundMetresStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Metres) * 100.0f;
}

int32 UCataclysmProjectileSkill::SwingAround(AActor* Caster)
{
	EnemiesSwungAt = 0;
	if (!Caster)
	{
		return 0;
	}
	// "EVERY ENEMY WITHIN 6 METERS", widened by area of effect as every circle a skill strikes is, round where the use is
	// cast from.
	const float ReachCm = SwungAroundCm() * AreaOfEffectMultiplier();
	const TArray<AActor*> Targets = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Caster, Origin, ReachCm);
	// THE SKILL'S OWN BLOW ON EACH, ONCE. It lays the cell's pull, "hauls each to your feet": Gallows Chain's
	// `ForcedMovementDistance=12` is longer than any reach the swing has, so every one arrives. AND ITS CRIPPLE ON EACH
	// THE BLOW LANDED ON, as a beam's landing lays its named effects: a named effect is laid without a roll, so "100%
	// Cripple chance" is what the cell already does.
	{
		FCataclysmAreaStrike SwungRound(*this, AreaFor(Origin, ReachCm));
		HitTargets(Targets);
	}
	for (AActor* Target : Targets)
	{
		if (BlowLandedOn(Target))
		{
			ApplyNamedEffectsTo(Target);
		}
	}
	// NO CIRCLE IS DRAWN where it reached: the owner, 2026-12-14, chose no floor circle on any player skill.
	EnemiesSwungAt = Targets.Num();
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' was swung around its caster, %.0fcm, and struck %d."), *SkillName, ReachCm,
		   EnemiesSwungAt);
	return EnemiesSwungAt;
}

const TCHAR* UCataclysmProjectileSkill::ProjectileGlancesBetweenFirstTwoStat = TEXT("projectile_glances_between_first_two");
const TCHAR* UCataclysmProjectileSkill::ProjectileCarriesYouStat = TEXT("projectile_carries_you");

bool UCataclysmProjectileSkill::CarriesYouWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Emberhurl's tag set.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(ProjectileCarriesYouStat), SkillTags, 0.0f) > 0.0f;
}

bool UCataclysmProjectileSkill::GlancesBetweenFirstTwoWithRows() const
{
	// ASKED AS `SeeksCursedWithRowsCm` ASKS, with the skill's tags.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(ProjectileGlancesBetweenFirstTwoStat), SkillTags, 0.0f) > 0.0f;
}

AActor* UCataclysmProjectileSkill::EnemyToHook(const FVector& From, const FVector& To) const
{
	const FVector Facing = (To - From).GetSafeNormal2D();
	if (Facing.IsNearlyZero())
	{
		return nullptr;
	}
	// `FindEnemiesInCone` ANSWERS NEAREST FIRST, so the farthest is the last.
	const TArray<AActor*> InCone = UCataclysmTargeting::FindEnemiesInCone(
		GetWorld(), Avatar(), From, Facing, ScaledRangeCm(), HookConeDegrees);
	return InCone.IsEmpty() ? nullptr : InCone.Last();
}

void UCataclysmProjectileSkill::FireTheSplit(ACataclysmProjectile* Parent)
{
	AActor* Caster = Parent ? Parent->GetOwner() : nullptr;
	// A SPLIT FORKS WHERE THE SHOT STOPPED IN AN ENEMY; SPLINTERS (DTH-STF-H-3, 2026-12-14) ARE WHERE IT ENDED, which the
	// shot never sets where it forked. The rest is the same for both.
	const bool bSplinters = Parent && !Parent->SplitWhereItStopped() && Parent->SplinteredWhereItEnded();
	// AND A BOUNCE (DTH-FST-S-2, 2026-12-14) IS ONE MORE VIAL, from where the shot broke to the enemy it chose.
	const bool bBounce =
		Parent && !Parent->SplitWhereItStopped() && !bSplinters && Parent->BouncesOnWhereItBroke();
	if (!Caster || (bBounce ? 1 : bSplinters ? Parent->SplintersAtEndInto : Parent->SplitsInto) <= 0)
	{
		return;
	}

	// FROM WHERE IT STOPPED, ON ITS WAY THERE, FOR WHAT WAS LEFT OF ITS RANGE: the sentence describes one throw, not three
	// (judgement B). AND A SHARD NEVER LESS THAN `SplinterFlightCm`.
	const FVector At = Parent->GetActorLocation();
	const FVector Heading = Parent->TravelDirection();
	const float RangeLeftCm =
		bSplinters ? FMath::Max(Parent->RemainingRangeCm, SplinterFlightCm) : Parent->RemainingRangeCm;

	// ONE ENEMY IS STRUCK BY AT MOST ONE PROJECTILE OF ONE USE (ruled 2026-10-12), the swords among them: they join the
	// parent's record, or a record made now for a parent fired alone. AND THE SHOTGUN STAT LIFTS THAT, as it does for a
	// fan (2026-12-05). AND THEIR DETONATIONS ARE ONE GROUP WITH THE PARENT'S, made now for a parent fired alone, and set
	// on the parent before its own finish reads it. Null for a skill that can shotgun.
	const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> LandedOn = Parent->LandedOnInItsUse.IsValid()
		? Parent->LandedOnInItsUse
		: MakeShared<TMap<TWeakObjectPtr<AActor>, int32>>();
	// THE PARENT KEEPS IT, for the lances of the minions its own finish detonates (DTH-STF-H-1, 2026-12-21). Its strikes
	// are made, so nothing it does itself reads it again.
	Parent->LandedOnInItsUse = LandedOn;
	const bool bSwordsShotgun = CanShotgun();
	if (!Parent->DetonationsOfItsUse.IsValid())
	{
		Parent->DetonationsOfItsUse = NewGroupRecord();
	}

	// AND EACH IS COUNTED AS THE PARENT WAS: a single throw's swords keep its use running until the last has finished,
	// and a rack's are among the shots its kill cap waits for. A parent from a use already over is neither, and its swords
	// change nothing about the use that runs now, as the parent's own finish does not.
	const bool bRack = ThrowsRepeatedly();
	const bool bOfThisUse = Parent == InFlight || AlsoInFlight.Contains(Parent);
	const bool bOfThisRack = RackShotsOfThisUse.Contains(Parent);

	const int32 Swords = bBounce ? 1 : bSplinters ? Parent->SplintersAtEndInto : Parent->SplitsInto;
	for (int32 Index = 0; Index < Swords; ++Index)
	{
		const FVector Way = Heading.RotateAngleAxis(SplitDegreesFor(Index, Swords), FVector::UpVector);
		ACataclysmProjectile* Sword = FireOneOfTheUse(
			Caster, At, bBounce ? Parent->WhereItBouncesTo() : At + Way * RangeLeftCm, /*FlightSeconds=*/0.0f);
		if (!Sword)
		{
			// Nothing left of the range to fly, or the world refused to spawn it.
			continue;
		}
		Sword->BeginsAsASplitOf(*Parent);
		Sword->JoinsAUse(LandedOn, SplitSwordNumbersFrom + SplitSwordsFired);
		++SplitSwordsFired;
		Sword->bShotguns = bSwordsShotgun;
		Sword->DetonationsOfItsUse = Parent->DetonationsOfItsUse;
		if (bRack)
		{
			Sword->OnFinished.AddUObject(this, &UCataclysmProjectileSkill::OnRackShotFinished);
			if (bOfThisRack)
			{
				RackShotsOfThisUse.Add(Sword);
			}
		}
		else
		{
			Sword->OnFinished.AddUObject(this, &UCataclysmProjectileSkill::OnProjectileFinished);
			if (bOfThisUse)
			{
				FiredThisUse.Add(Sword);
				AlsoInFlight.Add(Sword);
			}
		}
	}
}

const TCHAR* UCataclysmProjectileSkill::DetonatedMinionsLanceMetresStat = TEXT("detonated_minions_lance_metres");

float UCataclysmProjectileSkill::DetonatedMinionsLanceCm() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(DetonatedMinionsLanceMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

void UCataclysmProjectileSkill::DriveALanceFromEachDetonated(ACataclysmProjectile& Finished, bool bOfThisUse)
{
	const TArray<FVector> Places = MoveTemp(DetonatedAt);
	DetonatedAt.Reset();
	const float LengthCm = Places.IsEmpty() ? 0.0f : DetonatedMinionsLanceCm();
	AActor* Caster = Finished.GetOwner();
	if (LengthCm <= 0.0f || !Caster)
	{
		return;
	}

	// THEY JOIN THE RECORD OF WHOM THE USE'S LANCES HAVE LANDED ON, or one made now for a lance thrown alone.
	const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> LandedOn = Finished.LandedOnInItsUse.IsValid()
		? Finished.LandedOnInItsUse
		: MakeShared<TMap<TWeakObjectPtr<AActor>, int32>>();
	const bool bLancesShotgun = CanShotgun();

	// WHOM A LANCE HAS STRUCK, and below whom one of these will: they leave together, so without that every minion would
	// aim at the same enemy.
	TSet<const AActor*> Taken;
	for (const AActor* One : Finished.EnemiesItSplitFrom())
	{
		Taken.Add(One);
	}
	for (const TPair<TWeakObjectPtr<AActor>, int32>& One : *LandedOn)
	{
		Taken.Add(One.Key.Get());
	}

	for (const FVector& From : Places)
	{
		// NEAREST FIRST, as the search lists them.
		const AActor* Aim = nullptr;
		for (const AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Caster, From, LengthCm))
		{
			if (!Taken.Contains(Near))
			{
				Aim = Near;
				break;
			}
		}
		if (!Aim)
		{
			continue;
		}
		FVector Way = Aim->GetActorLocation() - From;
		Way.Z = 0.0f;
		const FVector To =
			From + (Way.IsNearlyZero() ? Finished.TravelDirection() : Way.GetSafeNormal()) * LengthCm;
		ACataclysmProjectile* Lance = FireOneOfTheUse(Caster, From, To, /*FlightSeconds=*/0.0f);
		if (!Lance)
		{
			continue;
		}
		Lance->BeginsAsALanceDrivenBy(Finished, /*bMayStrikeWhomItStruck=*/bLancesShotgun);
		Lance->JoinsAUse(LandedOn, SplitSwordNumbersFrom + SplitSwordsFired);
		++SplitSwordsFired;
		Lance->bShotguns = bLancesShotgun;
		Lance->DetonationsOfItsUse = Finished.DetonationsOfItsUse;
		Lance->OnFinished.AddUObject(this, &UCataclysmProjectileSkill::OnProjectileFinished);
		for (const AActor* Along :
			 UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Caster, From, To, ScaledRadiusCm(), PierceWithRows() + 1))
		{
			Taken.Add(Along);
		}

		// AND THE USE STAYS OPEN UNTIL IT HAS FINISHED, as it does for a split's swords. The one that detonated these has
		// already been taken off the use's list, so the first of these may be the only one in the air.
		if (bOfThisUse)
		{
			FiredThisUse.Add(Lance);
			if (InFlight)
			{
				AlsoInFlight.Add(Lance);
			}
			else
			{
				InFlight = Lance;
			}
		}
	}
}

const TArray<FName>& UCataclysmProjectileSkill::ThrownWeaponBases()
{
	static const TArray<FName> Bases = {
		TEXT("Weapon_Sword"),
		TEXT("Weapon_Greatsword"),
		TEXT("Weapon_Dagger"),
		TEXT("Weapon_Axe"),
		TEXT("Weapon_Greataxe"),
	};
	return Bases;
}

const TArray<FName>& UCataclysmProjectileSkill::SpinningThrowRows()
{
	static const TArray<FName> Rows = {
		TEXT("War_Greataxe_Special"),
		TEXT("Demonic_Greataxe_Special"),
		TEXT("Demonic_Axe_Heavy"),
		TEXT("Demonic_Axe_Ultimate"),
		TEXT("Demonic_Axe_Special"),
	};
	return Rows;
}

FName UCataclysmProjectileSkill::ThrownWeaponBaseFor(const FGameplayTagContainer& Tags)
{
	const FGameplayTag Spell = FGameplayTag::RequestGameplayTag(TEXT("Type.Spell"), /*ErrorIfNotFound=*/false);
	if (Spell.IsValid() && Tags.HasTagExact(Spell))
	{
		return NAME_None;
	}
	const FName Base = UCataclysmBuriedWeapon::WeaponBaseFor(Tags);
	return ThrownWeaponBases().Contains(Base) ? Base : NAME_None;
}

void UCataclysmProjectileSkill::DrawTheThrownWeapon(ACataclysmProjectile* Shot) const
{
	// AS LARGE AGAIN AS THE LINE IT STRIKES IS WIDER than its row says, for a skill with effects of its own (ruled 2026-12-23): Emberhurl's
	// axe passed 1.5 m from enemies it struck.
	const bool bGrows = Shot && Shot->bPierces && Params.RadiusCm > 0.0f && DrawsItsOwnEffects();
	DrawTheWeaponThrownBy(Shot, SkillTags, SkillRow, bGrows ? Shot->BodyRadiusCm / Params.RadiusCm : 1.0f);
}

void UCataclysmProjectileSkill::DrawTheWeaponThrownBy(ACataclysmProjectile* Shot, const FGameplayTagContainer& Tags,
													  FName Row, float TimesAsLarge)
{
	if (!Shot)
	{
		return;
	}
	// A BASE WHOSE MESH DID NOT LOAD IS NOT ASKED AGAIN IN THIS RUN, as the buried axe does: `MeshFor` warns each
	// time, which is every throw in a worktree without the art pack.
	static TSet<FName> BasesWithNoMesh;
	const FName Base = ThrownWeaponBaseFor(Tags);
	if (Base.IsNone())
	{
		return;
	}
	// THE SPIN IS SET FIRST, mesh or none, so what spins does not hang on the art being present.
	const bool bSpins = SpinningThrowRows().Contains(Row);
	if (BasesWithNoMesh.Contains(Base))
	{
		Shot->SpinsAsThrown(bSpins ? ThrownWeaponTurnsPerSecond : 0.0f);
		return;
	}
	const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
	float Scale = 1.0f;
	UStaticMesh* Mesh = UCataclysmWeaponMeshes::MeshFor(Table, Base, Scale);
	if (!Mesh)
	{
		BasesWithNoMesh.Add(Base);
		Shot->SpinsAsThrown(bSpins ? ThrownWeaponTurnsPerSecond : 0.0f);
		return;
	}
	Shot->DrawAsAThrownWeapon(Mesh, UCataclysmWeaponMeshes::ThrownFor(Table, Base, Mesh->GetBounds(), Scale * TimesAsLarge, bSpins));
	// After it is laid, so the spin turns it from there.
	Shot->SpinsAsThrown(bSpins ? ThrownWeaponTurnsPerSecond : 0.0f);
}

void UCataclysmProjectileSkill::LetItGlance(ACataclysmProjectile* Shot)
{
	const int32 Glances = BouncesWithRows();
	if (!Shot || Glances <= 0)
	{
		return;
	}

	const bool bScalesOnBounce = UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Bounce"));
	const float PerGlance = bScalesOnBounce
		? GetDamagePercent() * Params.IncreasedDamagePer / 100.0f
		: 0.0f;
	// A SKILL THAT STATES NO BOUNCE KEEPS ITS BLAST. Ruled 2026-10-07: its bounces all come from a row, and the
	// row only adds, so the shot strikes each enemy it glances from and goes off in its radius where it finally
	// stops. A skill that states its own bounces, Carom, keeps its own rule and does not go off.
	Shot->GlancesOnward(
		Glances,
		Params.RangeCm > 0.0f ? ScaledRangeCm() : ScaledRadiusCm(),
		PerGlance,
		/*bInKeepsItsBlast=*/Params.Bounces <= 0);
}

void UCataclysmProjectileSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// THE KEY IS DOWN AT THE START OF EVERY USE, and no rack is held until one starts (DEM-AXE-U-5).
	bKeyReleasedThisUse = false;
	bHeldRackThisUse = false;
	// AND NO PRESS OF THIS USE HAS GONE TO ITS PROJECTILE OR RECALLED A LANCE YET (DTH-DAG-S-2, DTH-SPR-S-1, 2026-12-14).
	bWentToTheShot = false;
	bLanceStands = false;
	bRecalling = false;
	Recalls = 0;
	if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	// WHERE IT STARTS, before anything below asks where it is cast from: the creature a row of the skill's own casts it
	// through (DEM-STF-H-6, 2026-12-18), or the gadget one fires it from (Armor Piercing Bolt, 2026-12-21); with neither, the
	// player or a minion of theirs (Gathering Dark, 2026-12-21).
	ChooseWhereItStarts(CommandedToCastThrough());

	// A ROW THAT PLACES A TRAP (W8, issue #2972, slice WS3) PLACES IT AND THROWS NOTHING: the trap casts this row later,
	// its shot flying from the trap at the enemy that set it off.
	if (PlaceItsTrapInstead())
	{
		return;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	Landings = 0;
	bPulledAtDelayStart = false;
	PulledAtDelayStart = 0;
	bPulledFirst = false;

	// The aim fixed here and not re-read later. A projectile that followed the
	// cursor after it was thrown would be a homing missile, which none of these
	// are. (A shot that flies its whole range works out its line again at the
	// release, from where it then leaves through the point aimed at here; see the
	// release below. The point itself is not read again.)
	//
	// WHERE IT IS AIMED IS FIXED WHEN THE PLAYER ASKS, NOT WHEN IT LEAVES.
	// Issue #1133 put a wait between the two, and reading the cursor at the far
	// end of that wait would let a shot curve toward a cursor moved during the
	// wind-up. It would also disagree with the body, which turned to face this
	// point in CommitAndBegin before the wait began.
	//
	// A SHOT THAT FLIES STRAIGHT GOES ITS WHOLE RANGE ALONG THE AIM, WHEREVER THE CURSOR STANDS. The owner, 2026-12-02,
	// after "Armor piercing bolt seems to have an incredibly short range": "Every straight-flying player projectile flies
	// its full range in the aimed direction, piercing ones included ... Lobbed shots, traps and placed areas still land
	// at the cursor." Until then every shot ended at the aimed point when that was nearer than its range, so a bolt aimed
	// at the floor three metres ahead flew three metres. The aim still gives the direction (`AimDirection`, from where
	// the use is cast); only how far it goes changed. `FliesItsWholeRange` says which rows; the rest still end where
	// they were aimed, clamped to the range, as before.
	//
	// THE AIM IS KEPT AS IT STOOD, for a shot that flies its whole range to read again at the release: where the use
	// was cast from, the point aimed at (the cursor's, or the clicked enemy's place now), and the direction between.
	// The Destination set here is that shot's until the release replaces it; see below.
	OriginAtPress = CastOrigin();
	AimedAtPress = AimPoint();
	AimDirectionAtPress = AimDirection();
	Destination = FliesItsWholeRangeWithRows()
		? OriginAtPress + AimDirectionAtPress * ScaledRangeCm()
		: AimedPointWithin(ScaledRangeCm());

	// A ROW THAT ENDS A STRAIGHT SHOT AT THE CURSOR ENDS IT NO NEARER THAN `LandsAtAimShortestCm` (Spinning Axe's skill
	// enchantment, WAR-GAX-S-5, 2026-12-14). A judgement of the coordinating session: a cursor on the caster would
	// otherwise turn a returning axe back on the spot. A row's own `LandsAtAim=1` keeps the aim as it is.
	//
	// AND AN AIM ON THE CASTER ITSELF IS THE SHORTEST THROW ALONG THE FACING, ruled by the coordinating session the same
	// day: `AimedPointWithin` answers such an aim with a whole range out, and 12 metres is not what a player aiming at
	// their own feet expects.
	if (LandsAtAimWithRows())
	{
		const FVector AimedOffset = FVector(AimedAtPress.X, AimedAtPress.Y, OriginAtPress.Z) - OriginAtPress;
		const FVector Offset = AimedOffset.IsNearlyZero() ? FVector::ZeroVector : Destination - OriginAtPress;
		const float Shortest = FMath::Min(LandsAtAimShortestCm, ScaledRangeCm());
		if (Offset.SizeSquared() < Shortest * Shortest)
		{
			Destination = OriginAtPress
				+ (Offset.IsNearlyZero() ? AimDirectionAtPress : Offset.GetSafeNormal()) * Shortest;
		}
	}

	// A FLYING SHOT CAST AT THE PLACE IT LEAVES FROM, A TRAP'S, STILL FLIES 10 CENTIMETRES (2026-12-23): `Fire` makes no
	// shot of a flight of no length, and a shot that hangs before it bursts would then never hang.
	if (bFreeRepeatHasOrigin && Params.SpeedCmPerSecond > 0.0f && FVector::DistSquared2D(Destination, OriginAtPress) < 1.0f)
	{
		Destination = OriginAtPress + AimDirectionAtPress * ShortestFlightCm;
	}

	// AND IT IS THE POINT THIS USE MARKED, the War weapon skills' shared piece B (issue #2972, slice WS3): a row stating
	// `CastDelay` resolves here after its delay, and a scattered rack spreads round it. Fixed now, at the press.
	//
	// OR WHERE THE CASTER STANDS, for a row that fires the shot straight up to come down there (Artillery Strike's skill
	// enchantment, WAR-2HXB-U-5, 2026-12-14): "comes down 1.5 seconds later where you stood when you fired it".
	const float LandsWhereCastAfterSeconds = LandsWhereCastAfterSecondsWithRows();
	if (LandsWhereCastAfterSeconds > 0.0f)
	{
		Destination = OriginAtPress;
	}
	MarkedPoint = Destination;

	// AND IT LEAVES WHEN THE THROW REACHES ITS RELEASE. Issue #1133. Until then
	// the shot appeared in the frame the ability activated, before the arm had
	// moved.
	//
	// THE ORIGIN IS TAKEN AT THAT MOMENT AND NOT BEFORE IT, unlike the
	// destination, because it is where the projectile physically comes from and
	// the character may have walked during the wind-up. A shot leaving from
	// where the character used to stand would be visibly wrong.
	//
	// THE RELEASE IS NAMED, SO IT CAN BE HELD (slice WS3's shared piece B): run when the swing connects for every row,
	// and `CastDelay` seconds after that for a row stating one. See below.
	const TFunction<void()> Release = [this]()
	{
		AActor* Caster = Avatar();
		if (!Caster)
		{
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
					   GetCurrentActivationInfo(), true, true);
			return;
		}

		// FROM WHERE THE USE IS CAST: the caster's own place, or the gadget's for a gadget's copy. Ruled 2026-10-14;
		// see `CastOrigin`. Everything below that reads `Origin` -- the throw, the lob, a beam's line, a return's
		// way back, the ground along the flight -- reads it from there.
		Origin = CastOrigin();

		// A SHOT FIRED STRAIGHT UP COMES DOWN ON THE MARKED POINT, wherever the caster has walked since (WAR-2HXB-U-5,
		// 2026-12-14): it is fired from that point, so it has no way across the ground to fly and resolves there.
		if (LandsWhereCastAfterSecondsWithRows() > 0.0f)
		{
			Origin = Destination;
		}

		// A SHOT THAT FLIES ITS WHOLE RANGE IS AIMED AGAIN FROM HERE, THROUGH THE POINT AIMED AT THE PRESS. The owner,
		// 2026-12-03: "my projectile attacks are being effected by my movement. So if i'm strafing right and I shoot, the
		// projectiles misses the target." Its end was fixed at the press, a whole range out along the aim from where the
		// character then stood, while it leaves from here; a character that moved during the wind-up sent it past the
		// point it aimed at by nearly the distance moved. Ruled by the coordinating session the same day: the line from
		// here through the aimed point, when that point was a real aim and still lies ahead, and otherwise the direction
		// chosen at the press (`FullRangeDirectionAtRelease`). The aimed point is not read again: a cursor moved during
		// the wind-up still moves nothing. Every other row keeps the Destination of the press. A fan's other projectiles
		// turn about this one's line (`FanAim` below), so they follow it.
		if (FliesItsWholeRangeWithRows())
		{
			Destination = Origin + FullRangeDirectionAtRelease(OriginAtPress, AimedAtPress, AimDirectionAtPress, Origin)
				* ScaledRangeCm();
		}

		// A LINE BOUND BETWEEN TWO ENEMIES, IF THE ROW ASKS FOR ONE. The Whip's
		// Tether: "bind two enemies within 12 meters together with a burning
		// line." Its `TetherTargets`, `TetherLength` and `TetherDuration` were
		// parsed and read by nothing at all until 2026-09-02.
		//
		// AT THE MOMENT OF RELEASE AND NOT WHEN THE BOLT ARRIVES. The row binds
		// "two enemies within 12 meters", which is a statement about the fight
		// when the whip is thrown; waiting for the bolt would bind whichever two
		// happened to be nearest a fifth of a second later, and a Tether thrown
		// at a group that then scattered would bind nobody.
		//
		// THE BOLT IS NOT WHAT BINDS THEM, WHICH IS WHY THIS IS NOT IN
		// `ACataclysmProjectile`. The row does not say the line is drawn between
		// what the whip hit; it says two enemies within range are bound. The
		// projectile still flies and still sets alight what it touches.
		BindTether(Caster);

		// THE RECORD OF THE FERVOUR THIS USE PAYS FOR ENEMIES HIT, MADE FRESH FOR EACH USE and handed to every shot it
		// fires, a rack's included, so the row's cap a cast is the use's and not each shot's. Issue #2885, the Death
		// draft's N19, slice DS5: the Spear's Soul Lance, "at most 4 a throw" however many lances a row of the user's
		// adds (a judgement of the draft's, kept). Nought paid until a shot lands; a row stating no `HitFervour` pays
		// nothing into it.
		HitFervourOfThisUse = MakeShared<float>(0.0f);

		// A ROW MAY SWING THE CHAIN ONCE AROUND THE CASTER INSTEAD OF THROWING IT: Gallows Chain's skill enchantment,
		// DTH-WHP-S-6, accepted 2026-12-13. Nothing is fired, so nothing below runs, a row's hook on the farthest enemy
		// included (ruled the same day: the swing wins), and the use ends in this frame.
		if (SwungAroundCm() > 0.0f)
		{
			SwingAround(Caster);
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
			return;
		}

		// A RACK RATHER THAN ONE THROW: a row stating a Count beside an Interval,
		// Butcher's Bill's thirty axes the first of them. It needs the ability to
		// stay alive across all of them rather than ending when the first lands.
		//
		// UNLESS A ROW LOOSES THE RACK AT ONCE IN A RING (Restless Spirits' skill enchantment, DTH-WND-S-5, 2026-12-12):
		// then the whole rack is one use's projectiles, fired below as a fan's are, round the whole circle.
		const bool bRing = RingsAtOnce();
		if (ThrowsRepeatedly() && !bRing)
		{
			BeginEmptyingTheRack();
			return;
		}

		// A REAL ACTOR WHEN IT HAS A SPEED. It moves in steps and sweeps each
		// one, so who it hits is decided by where they stood as it went past
		// rather than by where they stand when it arrives, and a wall stops it.
		// Issue #164.
		// THIS SKILL'S OWN CRITICAL STRIKE CHANCE GOES WITH IT. A projectile
		// lands after this ability has ended, so it has to carry the chance
		// rather than read it off the character on arrival. Named explicitly
		// because the two arguments before it are defaulted. Issue #657.
		//
		// AND WHAT THIS SKILL JUST COST, for the same reason and with more at
		// stake. Blood Pyre is the one skill in the game with a health cost of
		// its own and it is a projectile, so this is the route that matters most
		// for the Masochist's Grand Tithe node. Reading the cost when the shot
		// landed would credit the blow with whatever the character last paid.
		// Issue #983.
		// AND IT LOBS IF THE ROW SAYS SO. Issue #1140. `Arc=0.25` in a Shape
		// Params cell says the shot peaks a quarter of the way up its own
		// length, which is a 45 degree throw and is what both lobbing enemies
		// state. Until this it was parsed, stored, and read by nothing: a
		// designer could write it, watch it validate, and get a flat shot with no
		// error anywhere.
		//
		// A FRACTION RATHER THAN A TIME, and `LobFlightSecondsFor` carries the
		// reason: a stated time makes every short lob a near-vertical mortar,
		// which is issue #474 on the Brute. The two enemies each did this
		// conversion in their own copy and now share this one.
		//
		// MEASURED ACROSS THE GROUND, so a target on a ledge does not change how
		// high the throw goes.
		//
		// ZERO FOR EVERY ROW THAT STATES NO ARC, which is all 403 of them today,
		// and `Fire` reads zero as a flat shot. So nothing behaves differently
		// until a row states one.
		//
		// OR A SKIPPING THROW (WAR-AXE-S-4, 2026-12-13): its first landing `SkipCm` along the aim (Q1), lobbed at the arc
		// Bolas's lob is given, whatever the row states. Not for a ring or a circling shot.
		const bool bSkips = !bRing && !Circles() && Skips();
		if (bSkips)
		{
			FVector SkipHeading = Destination - Origin;
			SkipHeading.Z = 0.0f;
			SkipHeading = SkipHeading.GetSafeNormal();
			if (SkipHeading.IsNearlyZero())
			{
				SkipHeading = AimDirection();
				SkipHeading.Z = 0.0f;
				SkipHeading = SkipHeading.GetSafeNormal();
			}
			Destination = Origin + SkipHeading * SkipCm();
		}
		const float FlightSeconds = ACataclysmProjectile::LobFlightSecondsFor(
			bSkips ? UCataclysmShapeParamRows::RowLobArcHeightFraction : Params.ArcHeightFraction,
			static_cast<float>(FVector::Dist2D(Origin, Destination)));

		// HOW MANY THIS USE PUTS IN THE AIR, AND WHERE THE FIRST IS AIMED. Ruled 2026-10-12, for "Skills get +1-4 to
		// projectile count". One for a user with no row, and then `FanAim` answers `Destination` itself, so that
		// use is what it was before. The rest of the use's projectiles are fired below, after the first.
		//
		// OR THE WHOLE RACK, IN A RING, when a row looses it at once (`RingsAtOnce`): `RingDegreesFor` apart, the first
		// along the aim. Each flies its whole range, as every straight shot does, and seeks no enemy.
		const int32 ProjectilesThisUse = bRing ? ProjectilesOfTheRing() : ProjectilesOfOneUse();
		const auto DegreesOfOneOfTheUse = [bRing](int32 Index, int32 Total)
		{
			return bRing ? RingDegreesFor(Index, Total) : FanDegreesFor(Index, Total);
		};
		FiredThisUse.Reset();
		AlsoInFlight.Reset();

		// AND THE SAME BLOW ONCE MORE, WITHOUT THE DELAY THAT HOLDS ITS USER, for a use made twice: Worldbreaker (2026-12-23).
		if (MadeTwiceShare > 0.0f)
		{
			FCataclysmWeaponSkill Again = RowForItsTrap();
			Again.Params.CastDelaySeconds = 0.0f;
			Again.Params.bHoldsDuringDelay = false;
			FCataclysmUseFigures Figures = FiguresOfThisUse();
			Figures.MoreMultiplier *= MadeTwiceShare;
			StrikeOnceMoreLater(Again, Figures, Origin, Destination, SecondsToASecondBlow);
		}

		// THROUGH `FireOneOfTheUse`, AS EVERY PROJECTILE OF A USE IS FIRED: the fan's below, a rack's and a split's. It tells
		// the shot where its use was cast from and by whom, the use's Fervour record, its glances and its split, which
		// this block set by hand until 2026-12-09.
		InFlight = FireOneOfTheUse(
			Caster, Origin, FanAim(Origin, Destination, DegreesOfOneOfTheUse(0, ProjectilesThisUse)), FlightSeconds);

		if (!InFlight)
		{
			// No speed, or nowhere to fly. A beam: Infernal Lance drives a lance
			// forward and its description says it arrives at once.
			LandThenFinish();
			return;
		}


		// AND IT GLANCES ONWARD IF THE ROW SAYS SO. The Axe's Carom: "it glances
		// from them to the next nearest and onward through three more ... every
		// enemy it touches after the first adds 20% to its damage."
		//
		// THE SKILL'S OWN RANGE IS HOW FAR A GLANCE LOOKS. The row states no
		// separate reach for it, and a glance that could find an enemy the throw
		// itself could never have reached is not what "the next nearest" means
		// for an eleven metre throw.
		//
		// THE INCREASE APPLIES ONLY WHEN THE ROW COUNTS BOUNCES. Carom writes
		// `ScalingSource=Bounce`; a projectile that bounced and scaled off
		// something else would be taking its number from the wrong thing.
		//
		// TWENTY PER CENT OF WHAT THE SKILL DEALS, NOT TWENTY PERCENTAGE POINTS
		// ADDED TO IT, which is the same reading `ScaledDamagePercent` uses for
		// every other skill: `IncreasedDamagePer` moves the skill's own damage
		// percent, so 20 on a 250% Heavy is 50 points a glance and the throw
		// runs 250, 300, 350, 400. Adding a flat 20 instead would make the row's
		// "adds 20% to its damage" false on every slot but a 100% one.
		//
		// AND A ROW OF THE USER'S ADDS TO THE NUMBER. Ruled 2026-10-07: "Projectiles ricochet 1-4 times" is
		// `projectile_bounces`, added to the bounces the row states. A skill that states none glances that many
		// times, by the rule above: it strikes what it touches and no longer goes off in its radius. A
		// projectile that pierces never glances, whatever is added: `ACataclysmProjectile::HitAlongStep` reads a
		// glance only for one that does not pierce.
		// `FireOneOfTheUse` has told it, as it tells every projectile of a use.

		InFlight->OnFinished.AddUObject(
			this, &UCataclysmProjectileSkill::OnProjectileFinished);
		FiredThisUse.Add(InFlight);

		// AND THE REST OF THIS USE'S PROJECTILES, when a row of the user's adds any. Ruled 2026-10-12. Nothing below
		// runs for a use of one projectile.
		//
		// EACH IS FIRED AS THE FIRST WAS, with the same figures, from the same place, and is told to glance as the
		// first was. Only where it is aimed differs: `FanDegreesBetweenProjectiles` further round for each.
		//
		// THEY SHARE ONE RECORD OF WHICH OF THEM FIRST LANDED ON EACH ENEMY, so one enemy is landed on by at most
		// one projectile of this use. Made here, for this use alone: the next use makes its own, so it may strike
		// the same enemy again. See `ACataclysmProjectile::JoinsAUse`.
		//
		// NO PROJECTILE CAN FINISH BEFORE THIS LOOP DOES. `Fire` moves nothing; a projectile first moves on its own
		// next tick. So every one of them is listed before `OnProjectileFinished` is first called.
		//
		// UNLESS THE SKILL CAN SHOTGUN (`CanShotgun`, the shotgun stat ruled 2026-12-05): then every projectile of the use
		// may strike the same enemy. The record is kept all the same, for the landing that pays mana (`bShotguns`).
		//
		// AND THEY SHARE ONE RECORD OF WHOM THE DETONATIONS ALONG THEIR FLIGHTS HAVE STRUCK (`DetonationsOfItsUse`), so an
		// enemy caught in the blasts several of them set off is struck by the first. Null for a skill that can shotgun.
		if (ProjectilesThisUse > 1)
		{
			const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> LandedOn =
				MakeShared<TMap<TWeakObjectPtr<AActor>, int32>>();
			const bool bUseShotguns = CanShotgun();
			const TSharedPtr<FCataclysmStruckOnce> BlastsOfTheUse = NewGroupRecord();
			InFlight->JoinsAUse(LandedOn, 0);
			InFlight->bShotguns = bUseShotguns;
			InFlight->DetonationsOfItsUse = BlastsOfTheUse;

			for (int32 Index = 1; Index < ProjectilesThisUse; ++Index)
			{
				ACataclysmProjectile* Shot = FireOneOfTheUse(
					Caster, Origin, FanAim(Origin, Destination, DegreesOfOneOfTheUse(Index, ProjectilesThisUse)),
					FlightSeconds);
				if (!Shot)
				{
					// The world refused to spawn it. The first of the use is in the air, so the use goes on with
					// the ones it has.
					continue;
				}
				Shot->JoinsAUse(LandedOn, Index);
				Shot->bShotguns = bUseShotguns;
				Shot->DetonationsOfItsUse = BlastsOfTheUse;
				Shot->OnFinished.AddUObject(
					this, &UCataclysmProjectileSkill::OnProjectileFinished);
				FiredThisUse.Add(Shot);
				AlsoInFlight.Add(Shot);
			}
		}

		// AND EVERY SHOT OF THE USE CIRCLES THE PLAYER, when a row says so (WAR-SW-S-2, 2026-12-13): the first from the
		// aimed direction (Q2), the rest spaced evenly round the circle (Q7). After the fan above, so the shots are the
		// fan's and each is told before it first moves.
		if (Circles())
		{
			const float StartYaw = InFlight->TravelDirection().Rotation().Yaw;
			const int32 Swords = FiredThisUse.Num();
			for (int32 Index = 0; Index < Swords; ++Index)
			{
				if (ACataclysmProjectile* Shot = FiredThisUse[Index].Get())
				{
					Shot->CirclesItsThrower(OrbitCm(), OrbitSeconds(), OrbitSecondsPerTurn(),
											StartYaw - 360.0f * static_cast<float>(Index) / static_cast<float>(Swords));
				}
			}
		}

		// AND EVERY SHOT OF THE USE SKIPS ALONG THE GROUND, when a row says so (WAR-AXE-S-4, 2026-12-13): each along its own
		// heading, the fan's included (Q5), every hop taking the first hop's time. After the fan above, so each is told
		// before it first moves.
		if (bSkips)
		{
			for (const TWeakObjectPtr<ACataclysmProjectile>& Each : FiredThisUse)
			{
				if (ACataclysmProjectile* Shot = Each.Get())
				{
					Shot->SkipsAlongTheGround(SkipLandingsWithRows(), SkipCm(), SkipRadiusCm(), FlightSeconds);
				}
			}
		}

		// AND ONE MORE OF EACH FROM THE USER'S STANDING AXIS, WHEN A ROW SAYS SO (Lance of Nothing, 2026-12-23).
		FireFromTheAxisToo(Caster, FlightSeconds);

		// THE LAST SHOT HAS LEFT, AND THE SKILL RUNS ON WHILE IT FLIES. The skill-use slow, the owner's ruling of
		// 2026-12-06, lasts "until the last shot leaves", not while shots fly, so the act is over here. A rack returned
		// above and its act ends with the rack, at `EndAbility`.
		NoteTheActIsOver();

		// AND THE BASIC ATTACK'S USE IS OVER WITH IT, so the next swing waits for the weapon's interval and for no flight.
		// Ruled 2026-12-21. NAMED AS NOTHING THE SKILL WAITS FOR FIRST: left standing, `InFlight` would tell a hit during the
		// next wind-up that the shot has already gone.
		//
		// AND SO IS THE USE OF A SKILL WHOSE SHOT HANGS BEFORE IT BURSTS (`HangsBeforeItBurstsSecondsStat`), but not one
		// started in the user's name, whose ability is removed as its use ends. EACH SHOT IS TOLD: what a row says may
		// have changed by the time it bursts.
		const bool bItsShotHangs = !bFreeRepeat && InFlight && InFlight->HangsForSeconds > 0.0f;
		if (bItsShotHangs)
		{
			for (const TWeakObjectPtr<ACataclysmProjectile>& Each : FiredThisUse)
			{
				if (ACataclysmProjectile* Shot = Each.Get())
				{
					Shot->bItsUseIsOver = true;
				}
			}
		}
		if (UseEndsAsItsShotsLeave() || bItsShotHangs)
		{
			InFlight = nullptr;
			AlsoInFlight.Reset();
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		}
	};

	// SHARED PIECE B, A DELAYED CAST AT A DISTANT POINT (the War weapon skills, issue #2972, slice WS3): Artillery
	// Barrage's "Mark a target location up to 14 meters away. After a 1 second delay, ...". The point is `MarkedPoint`,
	// fixed above; the use has been paid for; and the release waits the row's `CastDelay` once the swing connects, so a
	// wind-up and a delay are both waited, one after the other. THE SKILL RUNS FOR THE WHOLE DELAY, so a hit that cancels
	// a running skill cancels this one too, and `EndAbility` clears the timer: a cancelled delay resolves nothing. A ROW
	// STATING NO DELAY RELEASES AS IT ALWAYS HAS, in the same call.
	//
	// A ROW THAT FIRES THE SHOT STRAIGHT UP WAITS ITS OWN SECONDS IN PLACE OF THE ROW'S DELAY (WAR-2HXB-U-5, 2026-12-14).
	// NOTHING IS DRAWN WHERE IT WILL FALL: the owner, 2026-12-14, "They don't need a ground marker at all if you're
	// talking about the player abilities", and asked about this marker, "Remove both".
	const bool bFallsWhereCast = LandsWhereCastAfterSeconds > 0.0f;
	const float Delay = bFallsWhereCast ? LandsWhereCastAfterSeconds : Params.CastDelaySeconds;
	WhenTheSwingConnects([this, Release, Delay, bFallsWhereCast]()
	{
		UWorld* World = GetWorld();
		if (Delay <= 0.0f || !World)
		{
			Release();
			return;
		}
		// A SHOT FIRED STRAIGHT UP IS SEEN COMING DOWN, timed to land on the marked point as the release resolves there
		// (the owner, 2026-12-14: "Artillery strike and barrage ... should show actual projectiles falling from the sky").
		// The arrow, pointing along its fall, from the caster's side. It strikes nothing: the release does, unchanged.
		if (bFallsWhereCast)
		{
			const float FallSeconds = FMath::Min(Delay, ACataclysmProjectile::SecondsToFall);
			const auto StartTheFall = [this, FallSeconds]()
			{
				AActor* Caster = Avatar();
				if (!Caster)
				{
					return;
				}
				FVector Side = Caster->GetActorLocation() - Destination;
				if (Side.IsNearlyZero(1.0f) || FVector(Side.X, Side.Y, 0.0f).IsNearlyZero(1.0f))
				{
					Side = -Caster->GetActorForwardVector();
				}
				FallingShot = ACataclysmProjectile::FallOnto(Caster, Destination, Side, FallSeconds,
															 StraightUpShotDrawnRadiusCm,
															 FCataclysmFallingArrow::Mesh(), SkillTags,
															 /*bPointsAlong=*/true);
			};
			if (Delay - FallSeconds <= 0.0f)
			{
				StartTheFall();
			}
			else
			{
				World->GetTimerManager().SetTimer(FallTimer, FTimerDelegate::CreateWeakLambda(this, StartTheFall),
												  Delay - FallSeconds, /*bLoop=*/false);
			}
		}
		// A ROW THAT DRAGS ITS CATCH IN BEFORE IT LANDS DOES IT NOW, AS THE DELAY BEGINS, and its moon is seen coming down
		// (`PullsAtDelayStart=1`, the Void Warhammer's Fallen Moon, 2026-12-21). NOT FOR A SHOT A WORN ROW SENDS STRAIGHT UP,
		// which waits that row's seconds and lands where the caster stood.
		if (!bFallsWhereCast && Params.bPullsAtDelayStart)
		{
			PullToTheMarkedPoint();
			DropTheMoon(Delay);
		}
		// A RACK THAT THROWS AT THE MARKED AREA CHOOSES ITS POINTS AHEAD and drops a bolt onto each, so each throw is seen
		// falling (falling projectiles part 3b, `BeginChoosingAhead`).
		if (!bFallsWhereCast && Params.ScatterRadiusCm > 0.0f && ThrowsRepeatedly())
		{
			BeginChoosingAhead(World->GetTimeSeconds() + Delay);
		}
		World->GetTimerManager().SetTimer(CastDelayTimer, FTimerDelegate::CreateWeakLambda(this, [Release]()
		{
			Release();
		}), Delay, /*bLoop=*/false);
	});
}

int32 UCataclysmProjectileSkill::PullToTheMarkedPoint()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	// SET WHETHER OR NOT ANYBODY WAS IN REACH: this use's one pull has been made.
	bPulledAtDelayStart = true;
	PulledAtDelayStart = 0;
	// IT PULLS BEFORE IT STRIKES, so Inversion leaves it a pull (the Singularity's tree, 2026-12-22).
	FCataclysmPullRules Rules;
	Rules.bStaysAPull = true;
	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(
		GetWorld(), Self, Destination, ScaledRadiusCm(), Params.MaxTargets);
	// AND WITH HEAVIEST BODY THE MOON COMES DOWN WHERE THE STRONGEST STANDS, who is where the others are pulled to.
	if (const TOptional<FVector> There = PullToTheStrongestFirst(Destination, Caught))
	{
		Destination = There.GetValue();
		PulledAtDelayStart = Caught.Num();
		return PulledAtDelayStart;
	}
	for (AActor* Enemy : Caught)
	{
		if (PullAndShowIt(Self, Enemy, Destination, Params.ForcedMovementDistanceCm, Rules))
		{
			++PulledAtDelayStart;
		}
	}
	return PulledAtDelayStart;
}

void UCataclysmProjectileSkill::DropTheMoon(float DelaySeconds)
{
	UWorld* World = GetWorld();
	if (!World || DelaySeconds <= 0.0f)
	{
		return;
	}

	const float FallSeconds = FMath::Min(DelaySeconds, ACataclysmProjectile::SecondsToFall);
	const auto StartTheFall = [this, FallSeconds]()
	{
		AActor* Caster = Avatar();
		if (!Caster)
		{
			return;
		}
		FVector Side = Caster->GetActorLocation() - Destination;
		Side.Z = 0.0f;
		if (Side.IsNearlyZero(1.0f))
		{
			Side = -Caster->GetActorForwardVector();
		}
		FallingShot = ACataclysmProjectile::FallOnto(Caster, Destination, Side, FallSeconds, MoonDrawnRadiusCm,
													 /*Body=*/nullptr, SkillTags, /*bPointsAlong=*/false);
	};
	if (DelaySeconds - FallSeconds <= 0.0f)
	{
		StartTheFall();
		return;
	}
	World->GetTimerManager().SetTimer(FallTimer, FTimerDelegate::CreateWeakLambda(this, StartTheFall),
									  DelaySeconds - FallSeconds, /*bLoop=*/false);
}

void UCataclysmProjectileSkill::BeginChoosingAhead(double RackStartsAt)
{
	ChosenPoints.Reset();
	ThrowsChosen = 0;
	LeadBolts.Reset();
	LeadRackStartsAt = RackStartsAt;
	LeadInterval = SecondsBetweenThrows();
	LeadRackCount = Params.Count > 0
		? FMath::Max(1, FMath::FloorToInt(static_cast<float>(Params.Count) * RackAttackSpeedRatio() + 1.0e-3f))
		: Params.Count;

	// NO BOLT FOR A THROW NEVER MADE: the rack stops at the row's `Count` (`ThrowOneAtTheMarkedArea`), at the scaled
	// count (`ThrowOne`) and when its `Duration` has run (`RackTimer`), whichever comes first.
	int32 Count = FMath::Min(Params.Count, LeadRackCount);
	if (Params.Duration > 0.0f && LeadInterval > 0.0f)
	{
		Count = FMath::Min(Count, FMath::FloorToInt((Params.Duration - 1.0e-3f) / LeadInterval) + 1);
	}
	LeadCount = FMath::Max(0, Count);

	UWorld* World = GetWorld();
	if (!World || LeadCount <= 0)
	{
		return;
	}
	const float FirstIn = static_cast<float>(RackStartsAt - ACataclysmProjectile::SecondsToFall - World->GetTimeSeconds());
	if (FirstIn <= 0.0f)
	{
		ChooseAheadWhatIsDue();
	}
	if (ThrowsChosen < LeadCount && LeadInterval > 0.0f)
	{
		World->GetTimerManager().SetTimer(LeadTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			ChooseAheadWhatIsDue();
		}), LeadInterval, /*bLoop=*/true, FirstIn > 0.0f ? FirstIn : LeadInterval);
	}
}

void UCataclysmProjectileSkill::ChooseAheadWhatIsDue()
{
	UWorld* World = GetWorld();
	AActor* Caster = Avatar();
	if (!World || !Caster || !IsActive())
	{
		if (World)
		{
			World->GetTimerManager().ClearTimer(LeadTimer);
		}
		return;
	}
	const double Now = World->GetTimeSeconds();
	const int32 PointsThisThrow = FMath::Max(1, ProjectilesOfOneThrow());
	const int32 PointsInTheRack = FMath::Max(1, Params.Count) * PointsThisThrow;
	const float FollowCmPerSecond = RackFollowsAimCmPerSecondWithRows();
	while (ThrowsChosen < LeadCount)
	{
		const double ThrowAt = LeadRackStartsAt + static_cast<double>(ThrowsChosen) * LeadInterval;
		if (ThrowAt - ACataclysmProjectile::SecondsToFall > Now + 1.0e-3)
		{
			break;
		}

		// THE MARKED POINT FOLLOWS THE AIM AS IT IS NOW, 0.75 s before the throw (WAR-XB-U-1): the step
		// `ThrowOneAtTheMarkedArea` took at the throw, taken at the choice instead, by the same distance a throw.
		if (FollowCmPerSecond > 0.0f && ThrowsChosen > 0)
		{
			const FVector Aimed = AimPoint();
			const FVector Toward(Aimed.X - Destination.X, Aimed.Y - Destination.Y, 0.0f);
			const float StepCm = FollowCmPerSecond * LeadInterval;
			Destination += Toward.Size() <= StepCm ? Toward : Toward.GetSafeNormal() * StepCm;
			MarkedPoint = Destination;
		}

		TArray<FVector>& Points = ChosenPoints.AddDefaulted_GetRef();
		const float FallSeconds = static_cast<float>(ThrowAt - Now);
		for (int32 Index = 0; Index < PointsThisThrow; ++Index)
		{
			const FVector Point = ScatterPoint(Destination, Params.ScatterRadiusCm,
											   ThrowsChosen * PointsThisThrow + Index, PointsInTheRack);
			Points.Add(Point);

			// THE ARROW, POINTING ALONG ITS FALL, from the caster's side, in the skill's colour; it strikes nothing.
			FVector Side = Caster->GetActorLocation() - Point;
			if (FVector(Side.X, Side.Y, 0.0f).IsNearlyZero(1.0f))
			{
				Side = -Caster->GetActorForwardVector();
			}
			if (FallSeconds > KINDA_SMALL_NUMBER)
			{
				ACataclysmProjectile* Bolt = ACataclysmProjectile::FallOnto(
					Caster, Point, Side, FallSeconds, FCataclysmShotModels::LobDrawnRadiusCm,
					FCataclysmFallingArrow::Mesh(), SkillTags, /*bPointsAlong=*/true);
				if (Bolt)
				{
					LeadBolts.Add(Bolt);
				}
			}
		}
		++ThrowsChosen;
	}
	if (ThrowsChosen >= LeadCount)
	{
		World->GetTimerManager().ClearTimer(LeadTimer);
	}
}

bool UCataclysmProjectileSkill::IsWaitingOutItsCastDelay() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(CastDelayTimer);
}

UCataclysmProjectileSkill* UCataclysmProjectileSkill::HeldCastOn(const AActor* Who)
{
	// THE CHANNELLED CAST, UNLESS A ROW FREES ITS CASTER (Worldbreaker's skill enchantment, WAR-HAM-U-3, 2026-12-14):
	// then it holds nobody, as Artillery Barrage's delay holds nobody.
	UCataclysmProjectileSkill* Channelled = ChannelledCastOn(Who);
	return Channelled && Channelled->CastDelayHoldsItsCaster() ? Channelled : nullptr;
}

UCataclysmProjectileSkill* UCataclysmProjectileSkill::ChannelledCastOn(const AActor* Who)
{
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return nullptr;
	}

	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		// A ROW THAT SAYS SO, WAITING OUT ITS DELAY NOW (the War weapon skills' slice WS4d, P21). Artillery Barrage waits
		// out a delay too and holds nobody: its row states no `HoldsDuringDelay`. The timer is what says whether the
		// delay is still running, so the hold ends the moment the effect resolves, and with any end of the use.
		UCataclysmProjectileSkill* Running = Cast<UCataclysmProjectileSkill>(Spec.GetPrimaryInstance());
		if (Running && Running->Params.bHoldsDuringDelay && Running->IsWaitingOutItsCastDelay())
		{
			return Running;
		}
	}

	return nullptr;
}

bool UCataclysmProjectileSkill::IsHoldingACast(const AActor* Who)
{
	return HeldCastOn(Who) != nullptr;
}

void UCataclysmProjectileSkill::BreakTheHeldCast(const FString& Why)
{
	if (!IsActive() || !IsWaitingOutItsCastDelay())
	{
		return;
	}

	UE_LOG(LogCataclysm, Log, TEXT("'%s' lost the cast it was channelling to %s; nothing resolves at the marked point."),
		   *SkillName, *Why);

	// ENDED AS A CANCELLED USE, which `EndAbility` answers by clearing `CastDelayTimer`: the release never runs.
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
}

FVector UCataclysmProjectileSkill::ScatterPoint(const FVector& Centre, float RadiusCm, int32 Index, int32 Total)
{
	if (RadiusCm <= 0.0f || Total <= 0)
	{
		return Centre;
	}
	// THE GOLDEN ANGLE, 137.5 degrees, in radians: each throw that far round from the last, so no two line up.
	static constexpr float ScatterGoldenAngleRadians = 2.39996323f;
	const int32 Which = FMath::Clamp(Index, 0, Total - 1);
	const float Share = FMath::Sqrt((static_cast<float>(Which) + 0.5f) / static_cast<float>(Total));
	const float Angle = ScatterGoldenAngleRadians * static_cast<float>(Which);
	return Centre + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * (RadiusCm * Share);
}

const TCHAR* UCataclysmProjectileSkill::ProjectileRackFollowsAimStat =
	TEXT("projectile_rack_follows_aim_metres_per_second");
const TCHAR* UCataclysmProjectileSkill::ProjectileRackBurstsTwicePercentStat =
	TEXT("projectile_rack_bursts_twice_percent");

float UCataclysmProjectileSkill::RackFollowsAimCmPerSecondWithRows() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileRackFollowsAimStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

float UCataclysmProjectileSkill::RackBurstsTwicePercentWithRows() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileRackBurstsTwicePercentStat), SkillTags, 0.0f))
				: 0.0f;
}

const TCHAR* UCataclysmProjectileSkill::ImpactEruptsAgainPercentStat = TEXT("impact_erupts_again_percent");

float UCataclysmProjectileSkill::EruptsAgainPercentWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Blood Pyre's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ImpactEruptsAgainPercentStat), SkillTags, 0.0f)) : 0.0f;
}

void UCataclysmProjectileSkill::BeginTheEruptions(const FVector& Point)
{
	UWorld* World = GetWorld();
	const float Share = EruptsAgainPercentWithRows();
	if (!World || Share <= 0.0f || !IsActive())
	{
		return;
	}

	// THE FIRST IMPACT OF A USE STARTS ITS COUNT AFRESH; a second shot's impact in the same use adds to it.
	if (EruptingShotsThisUse == 0)
	{
		EruptionsThisUse = 0;
		EruptionBlowsThisUse = 0;
		EruptionStruckBy.Reset();
	}
	const int32 Shot = ++EruptingShotsThisUse;

	// THE SKILL'S OWN FIGURE, NOT THE SHOT'S: a judgement of the proposal.
	const float Percent = GetDamagePercent() * Share / 100.0f;
	for (int32 Index = 1; Index <= EruptionsAfterImpact; ++Index)
	{
		++EruptionsPending;
		FTimerHandle& Timer = EruptionTimers.AddDefaulted_GetRef();
		World->GetTimerManager().SetTimer(
			Timer, FTimerDelegate::CreateUObject(this, &UCataclysmProjectileSkill::EruptOnce, Point, Shot, Percent),
			EruptionEverySeconds * Index, /*bLoop=*/false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' left no pyre: its impact erupts %d more times for %.1f%%."), *SkillName,
		   EruptionsAfterImpact, Percent);
}

void UCataclysmProjectileSkill::EruptOnce(FVector Point, int32 Shot, float Percent)
{
	EruptionsPending = FMath::Max(0, EruptionsPending - 1);
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (Self && World && IsActive())
	{
		// EVERY ENEMY NOW WITHIN THE RADIUS: a repeat in time strikes whatever is there (ruled 2026-12-19). BUT ONE SHOT'S
		// ERUPTIONS ONLY, unless the skill can shotgun: copies in space are instances.
		Point = GatherBeforeTheStrike(Point);
		// ITS SPLASH RISES AGAIN, whoever is there, and where it now strikes. A skill without one draws the burst.
		DrawTheLandingAt(Point, FVector::ForwardVector);
		TArray<AActor*> Again =
			UCataclysmTargeting::FindEnemiesInSphere(World, Self, Point, ScaledRadiusCm(), Params.MaxTargets);
		if (!CanShotgun())
		{
			Again.RemoveAll([this, Shot](AActor* One)
			{
				const int32* By = EruptionStruckBy.Find(One);
				return By && *By != Shot;
			});
		}
		for (AActor* Target : Again)
		{
			EruptionStruckBy.FindOrAdd(Target, Shot);
		}
		{
			FCataclysmAreaStrike Erupting(*this, AreaFor(Point, ScaledRadiusCm(), Params.MaxTargets), Percent, Params.MaxTargets);
			Erupting.MayNotStrike = [this, Shot](AActor* One)
			{
				return EruptionStruckBy.FindOrAdd(One, Shot) != Shot && !CanShotgun();
			};
			HitTargets(Again, Percent);
		}
		for (AActor* Target : Again)
		{
			if (IsValid(Target) && BlowLandedOn(Target))
			{
				ApplyNamedEffectsTo(Target);
			}
		}
		++EruptionsThisUse;
		EruptionBlowsThisUse += Again.Num();
	}

	// THE LAST ERUPTION A FINISHED USE WAITED FOR ENDS IT. A blow above may have ended it already.
	if (EruptionsPending <= 0 && bWaitingForEruptions && IsActive())
	{
		bWaitingForEruptions = false;
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UCataclysmProjectileSkill::StopTheEruptions()
{
	if (UWorld* World = GetWorld())
	{
		for (FTimerHandle& Timer : EruptionTimers)
		{
			World->GetTimerManager().ClearTimer(Timer);
		}
	}
	EruptionTimers.Reset();
	EruptionsPending = 0;
	EruptingShotsThisUse = 0;
	EruptionStruckBy.Reset();
	bWaitingForEruptions = false;
}

bool UCataclysmProjectileSkill::ThrowOneAtTheMarkedArea()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return false;
	}

	// AS MANY POINTS A THROW AS A THROW HAS PROJECTILES: one, or one plus what a row adds (issue #3098,
	// `ProjectilesOfOneThrow`). Each its own point of the spiral, the spiral spread over every point of the rack, so one
	// point a throw is the spiral it always was.
	const int32 PointsThisThrow = FMath::Max(1, ProjectilesOfOneThrow());
	const int32 PointsInTheRack = FMath::Max(1, Params.Count) * PointsThisThrow;

	// THE MARKED POINT FOLLOWS THE AIM, for a row of `ProjectileRackFollowsAimStat` (Artillery Barrage, WAR-XB-U-1,
	// approved 2026-12-14): before each throw after the first, toward the aimed point along the floor, by at most the
	// stat's speed over the time between throws, and never past it (ruled).
	// A THROW CHOSEN AHEAD TOOK ITS STEP WHEN IT WAS CHOSEN (`ChooseAheadWhatIsDue`).
	const bool bChosenAhead = ChosenPoints.IsValidIndex(ThrowsMade);
	if (const float FollowCmPerSecond = RackFollowsAimCmPerSecondWithRows();
		FollowCmPerSecond > 0.0f && ThrowsMade > 0 && !bChosenAhead)
	{
		const FVector Aimed = AimPoint();
		FVector Toward(Aimed.X - Destination.X, Aimed.Y - Destination.Y, 0.0f);
		const float StepCm = FollowCmPerSecond * SecondsBetweenThrows();
		Destination += Toward.Size() <= StepCm ? Toward : Toward.GetSafeNormal() * StepCm;
		MarkedPoint = Destination;
	}

	// AND EACH THROW BURSTS TWICE INSTEAD OF LAYING A MINE, for a row of `ProjectileRackBurstsTwicePercentStat` (WAR-XB-U-3).
	const float SecondBurstPercent = RackBurstsTwicePercentWithRows();

	// ONE ENEMY IS STRUCK BY AT MOST ONE POINT OF ONE THROW, as one enemy is landed on by at most one projectile of a
	// fanned throw (ruled 2026-10-12, R4, kept by the owner on 2026-12-05). A later throw may strike it again, as before.
	// UNLESS THE SKILL CAN SHOTGUN (`CanShotgun`, the shotgun stat ruled 2026-12-05): then every point strikes every enemy
	// in its radius.
	//
	// AND THE POINTS' DETONATIONS ARE ONE GROUP FOR THE THROW (`DetonationsStruck`), as a fanned use's are, so an enemy
	// caught in the blasts of several points' minions is struck by the first. Put back when the throw is done.
	const bool bThrowShotguns = CanShotgun();
	TGuardValue<TSharedPtr<FCataclysmStruckOnce>> OneGroupOfDetonations(
		DetonationsStruck, PointsThisThrow > 1 ? NewGroupRecord() : TSharedPtr<FCataclysmStruckOnce>());
	TSet<AActor*> StruckThisThrow;
	for (int32 Index = 0; Index < PointsThisThrow; ++Index)
	{
		// ITS OWN POINT OF THE MARKED AREA, the next of the spiral (slice WS3, Artillery Barrage's "rain down 18 explosive
		// bolts on the marked area over 3 seconds"). Landing at once, as a throw with no speed does.
		//
		// OR THE POINT CHOSEN FOR IT AHEAD, which a bolt has been seen falling onto (`ChooseAheadWhatIsDue`).
		const FVector Point = GatherBeforeTheStrike(bChosenAhead && ChosenPoints[ThrowsMade].IsValidIndex(Index)
			? ChosenPoints[ThrowsMade][Index]
			: ScatterPoint(Destination, Params.ScatterRadiusCm, ThrowsMade * PointsThisThrow + Index, PointsInTheRack));

		// EVERY ENEMY WITHIN THE ROW'S RADIUS OF IT, as a throw that lands strikes (`Land`), and the row's named effects
		// on those its blow landed on.
		TArray<AActor*> Targets =
			UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Point, ScaledRadiusCm(), Params.MaxTargets);
		if (!bThrowShotguns)
		{
			Targets.RemoveAll([&StruckThisThrow](AActor* One) { return StruckThisThrow.Contains(One); });
		}
		// AND WHOM ITS SECOND CENTRE STRIKES (Binary), which no later point of the throw strikes again.
		TSet<AActor*> AlsoStruck;
		{
			FCataclysmAreaStrike LandingHere(*this, AreaFor(Point, ScaledRadiusCm(), Params.MaxTargets), -1.0f, Params.MaxTargets);
			LandingHere.MayNotStrike = [&StruckThisThrow, &AlsoStruck, bThrowShotguns](AActor* One)
			{
				if (!bThrowShotguns && StruckThisThrow.Contains(One))
				{
					return true;
				}
				AlsoStruck.Add(One);
				return false;
			};
			HitTargets(Targets);
		}
		StruckThisThrow.Append(AlsoStruck);
		for (AActor* Target : Targets)
		{
			StruckThisThrow.Add(Target);
			if (BlowLandedOn(Target))
			{
				ApplyNamedEffectsTo(Target);
			}
		}

		// AND WHAT A FINISHED SHOT LEAVES WHERE IT LANDED (issue #3098): the ground the row states, or the zone a row of
		// the user's gives a shot that states none (`LeaveGroundForFlight`), and the caster's own minions there detonated
		// (`DetonateOwnMinionsAlong`, a circle of the shot's radius). Until 2026-12-05 a scattered throw left neither.
		LeaveGroundForFlight({Point, Point}, Point);
		DetonateOwnMinionsAlong(Point, Point, ScaledRadiusCm());

		// AND THE TRAP IT DEPLOYS WHERE IT LANDED, for a row stating `LeavesTrapWhereItLands=1`: "each bolt deploying a
		// proximity mine on landing". After the blow, so the bolt's own blast never sets off the mine it laid.
		if (SecondBurstPercent <= 0.0f && Params.bLeavesTrapWhereItLands && LeaveTrapAt(Point))
		{
			++TrapsLeftThisUse;
		}

		// THE SECOND BURST, `RackSecondBurstSeconds` later at the same point, for the stat's share of the bolt's figure,
		// striking every enemy then within the radius and laying the row's named effects again (ruled 2026-12-14). Held by
		// a weak pointer, so a skill gone by then strikes nothing. COUNTED WHILE IT WAITS (`SecondBurstsPending`), so the
		// rack's use stays open for it and its user is still there to strike for.
		if (SecondBurstPercent > 0.0f && GetWorld())
		{
			const float Percent = GetDamagePercent() * SecondBurstPercent / 100.0f;
			++SecondBurstsPending;
			FTimerHandle Unused;
			GetWorld()->GetTimerManager().SetTimer(
				Unused,
				FTimerDelegate::CreateWeakLambda(this, [this, Point, Percent]()
				{
					--SecondBurstsPending;
					ON_SCOPE_EXIT
					{
						// THE LAST BURST A FINISHED RACK WAITED FOR ENDS ITS USE.
						if (bWaitingForItsBolts && SecondBurstsPending <= 0 && IsActive() && RackShotsInTheAir() == 0)
						{
							bWaitingForItsBolts = false;
							StopThrowing();
						}
					};
					AActor* Bursting = Avatar();
					if (!Bursting || !GetWorld())
					{
						return;
					}
					const FVector There = GatherBeforeTheStrike(Point);
					TArray<AActor*> Again = UCataclysmTargeting::FindEnemiesInSphere(
						GetWorld(), Bursting, There, ScaledRadiusCm(), Params.MaxTargets);
					{
						FCataclysmAreaStrike BurstingAgain(*this, AreaFor(There, ScaledRadiusCm(), Params.MaxTargets), Percent,
														   Params.MaxTargets);
						HitTargets(Again, Percent);
					}
					for (AActor* Target : Again)
					{
						if (BlowLandedOn(Target))
						{
							ApplyNamedEffectsTo(Target);
						}
					}
					++SecondBurstsThisUse;
				}),
				RackSecondBurstSeconds, /*bLoop=*/false);
		}
	}

	++ThrowsMade;
	++Landings;
	if (ThrowsMade >= Params.Count)
	{
		// A RACK WITH SECOND BURSTS STILL TO STRIKE STAYS OPEN FOR THEM (WAR-XB-U-3): its throwing stops now, and the
		// last burst ends the use.
		if (SecondBurstsPending > 0 && IsActive())
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(ThrowTimer);
				World->GetTimerManager().ClearTimer(RackTimer);
			}
			bWaitingForItsBolts = true;
			return true;
		}
		StopThrowing();
	}
	return true;
}

bool UCataclysmProjectileSkill::UseEndsAsItsShotsLeave() const
{
	return GetDesignedSlot() == ECataclysmAbilitySlot::BasicAttack && !bFreeRepeat;
}

void UCataclysmProjectileSkill::OnProjectileFinished(
	ACataclysmProjectile* Projectile)
{
	// THE HAND CATCHES WHAT CAME BACK TO IT, unless its body already does something else for a later use.
	if (Projectile && Projectile->HasComeBack() && ItsBodyIsFree() && IsActive() && (Projectile == InFlight || AlsoInFlight.Contains(Projectile)))
	{
		MakeItsOwnMovement(ECataclysmMovementPart::End);
	}

	// A SHOT WHOSE USE ENDED AS IT LEFT THE HAND, the basic attack's. NOTHING ABOUT A USE: the one running now, if any, is a
	// later one, perhaps still winding up, and ending it here would take its shot from it. It is counted only while its own
	// use is still the latest, so `Landings` speaks of one use. OR A SHOT THAT HUNG BEFORE IT BURST (Dark Star, 2026-12-23).
	if (UseEndsAsItsShotsLeave() || (Projectile && Projectile->bItsUseIsOver))
	{
		if (Projectile)
		{
			if (Projectile->UseNumberItCarries() == UseNumber)
			{
				Landings += Projectile->LegsFlown();
			}
			FinishOneShot(Projectile);
		}
		return;
	}

	// ONE OF THIS USE'S PROJECTILES HAS FINISHED. Ruled 2026-10-12. For a use of one projectile `AlsoInFlight` is
	// empty and this is `InFlight = nullptr`, as it was. For a use of several, the next still in the air takes the
	// place of the one that finished, so `InFlight` is null only when the last has.
	//
	// A PROJECTILE THAT IS NEITHER is one an earlier use fired, finishing after that use was cut short and the skill
	// used again. It changes neither, so it cannot end this use; what it leaves below, it leaves as before.
	const bool bOfThisUse = Projectile && (Projectile == InFlight || AlsoInFlight.Contains(Projectile));
	if (!Projectile || Projectile == InFlight)
	{
		InFlight = nullptr;
		if (!AlsoInFlight.IsEmpty())
		{
			InFlight = AlsoInFlight[0];
			AlsoInFlight.RemoveAt(0);
		}
	}
	else
	{
		AlsoInFlight.Remove(Projectile);
	}

	if (Projectile)
	{
		// One per leg, so a throw that came back reports two the way a beam
		// that hits twice does.
		Landings += Projectile->LegsFlown();
		FinishOneShot(Projectile);
		// AND EACH MINION IT DETONATED DRIVES A LANCE OF ITS OWN, WHEN A ROW SAYS SO (DTH-STF-H-1, 2026-12-21).
		DriveALanceFromEachDetonated(*Projectile, bOfThisUse);
	}
	else
	{
		++Landings;
	}

	// THE USE ENDS WHEN THE LAST OF ITS PROJECTILES HAS FINISHED, AND NOT BEFORE. Ruled 2026-10-12. Each leaves its
	// own ground, buried weapon and spread curses above, through this skill, as it finishes. A skill that throws
	// once has always stayed active until its shot finished, and a use of several keeps that: until the last has
	// finished the skill reads as running, and `CanBeInterruptedByAHit` answers as it does for one shot in the air.
	if (InFlight)
	{
		return;
	}

	// A LANCE THAT STAYS DOES NOT END THE USE WHEN IT STOPS, WHEN A ROW SAYS SO (Soul Lance's skill enchantment,
	// DTH-SPR-S-1, 2026-12-14): it stands there, and the use waits for a press or for its seconds. Not the recall's own
	// shot, whose arrival ends the use. See `ProjectileStaysSecondsStat`.
	if (Projectile && !bRecalling && !bLanceStands && !bFreeRepeat && !Params.bReturns && FiredThisUse.Num() == 1
		&& StaysSeconds() > 0.0f)
	{
		LeaveTheLanceAt(Projectile);
		if (bLanceStands)
		{
			return;
		}
	}

	// A USE WHOSE IMPACT STILL HAS ERUPTIONS TO STRIKE STAYS OPEN FOR THEM (DEM-FST-S-5, `EruptionsPending`): the last
	// ends it.
	if (EruptionsPending > 0 && IsActive())
	{
		bWaitingForEruptions = true;
		return;
	}

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

const TCHAR* UCataclysmProjectileSkill::ProjectileRecastGoesToItStat = TEXT("projectile_recast_goes_to_it");

bool UCataclysmProjectileSkill::RecastGoesToIt() const
{
	// ASKED AS `OrbitMetres` ASKS: with the skill's tags, false with no row or no user.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine && Mine->StatForSkill(FName(ProjectileRecastGoesToItStat), SkillTags, 0.0f) > 0.0f;
}

bool UCataclysmProjectileSkill::GoToTheShot()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	ACataclysmProjectile* Shot = InFlight;
	if (!Self || !World || !Shot)
	{
		return false;
	}

	const FVector Knife = Shot->GetActorLocation();
	FVector Spot(Knife.X, Knife.Y, Self->GetActorLocation().Z);
	if (!World->FindTeleportSpot(Self, Spot, Self->GetActorRotation()))
	{
		UE_LOG(LogCataclysm, Log, TEXT("'%s' found no room where its projectile is, so the press did nothing."),
			   *SkillName);
		return false;
	}

	const FVector SelfWas = Self->GetActorLocation();
	Self->TeleportTo(Spot, Self->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
	UCataclysmMovement::NoteRelocatedInstantly(Self, SelfWas);
	bWentToTheShot = true;
	{
		// SEEN WHERE THE USER STOOD AND WHERE IT IS NOW, as a blink is. AS LARGE AS THE BODY: what the skill's radius says is the weapon's.
		const FVector SelfIs = Self->GetActorLocation();
		FCataclysmVisualPlace Place;
		Place.Body = Self;
		Place.At = SelfWas;
		Place.Toward = SelfIs;
		FCataclysmSkillVisuals::Play(Self, LooksAs(), ECataclysmVisualMoment::Leave, TypeItsEffectsAreDrawnAs(), Place);
		Place.At = SelfIs;
		Place.Toward = SelfIs + (SelfIs - SelfWas).GetSafeNormal2D() * 100.0;
		FCataclysmSkillVisuals::Play(Self, LooksAs(), ECataclysmVisualMoment::Arrive, TypeItsEffectsAreDrawnAs(), Place);
	}
	UE_LOG(LogCataclysm, Log, TEXT("'%s' took %s to its projectile at (%.0f, %.0f) and caught it."), *SkillName,
		   *GetNameSafe(Self), Spot.X, Spot.Y);

	// CAUGHT WHERE THE THROWER ARRIVES: its flight ends here, and with it the use (`OnProjectileFinished`).
	Shot->StopWhereItIs(TEXT("the thrower went to it and caught it"));
	return true;
}

const TCHAR* UCataclysmProjectileSkill::StrikesAllInOwnPullingGroundStat = TEXT("strikes_all_in_own_pulling_ground");
const TCHAR* UCataclysmProjectileSkill::ProjectileAlsoFromOwnGroundPercentStat =
	TEXT("projectile_also_from_own_ground_percent");
const TCHAR* UCataclysmProjectileSkill::GroundRecalledWithinMetresStat = TEXT("ground_recalled_within_metres");
const TCHAR* UCataclysmProjectileSkill::GroundRecalledPercentStat = TEXT("ground_recalled_percent");

void UCataclysmProjectileSkill::FireFromTheAxisToo(AActor* Caster, float FlightSeconds)
{
	const float Percent = FromWornRows(ProjectileAlsoFromOwnGroundPercentStat);
	const ACataclysmGroundZone* const Axis =
		Percent > 0.0f && Caster ? NearestGroundLeftBy(Caster, AxisRow, Caster->GetActorLocation()) : nullptr;
	if (!Axis)
	{
		return;
	}
	// AT THE HEIGHT THE OTHERS LEAVE FROM.
	const FVector From(Axis->GetActorLocation().X, Axis->GetActorLocation().Y, Origin.Z);
	// A RECORD OF THEIR OWN, so each enemy is struck by one of these, whatever the user's own shots strike.
	const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> LandedOn = MakeShared<TMap<TWeakObjectPtr<AActor>, int32>>();
	const bool bUseShotguns = CanShotgun();
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Fired(FiredThisUse);
	for (int32 Index = 0; Index < Fired.Num(); ++Index)
	{
		const ACataclysmProjectile* const Model = Fired[Index].Get();
		ACataclysmProjectile* const Shot = Model
			? FireOneOfTheUse(Caster, From, From + Model->TravelDirection() * FVector::Dist2D(Origin, Destination), FlightSeconds)
			: nullptr;
		if (!Shot)
		{
			continue;
		}
		Shot->DealsOnly(Percent);
		Shot->bStrikesFromAPoint = true;
		Shot->JoinsAUse(LandedOn, Index);
		Shot->bShotguns = bUseShotguns;
		Shot->OnFinished.AddUObject(this, &UCataclysmProjectileSkill::OnProjectileFinished);
		FiredThisUse.Add(Shot);
		AlsoInFlight.Add(Shot);
	}
}

bool UCataclysmProjectileSkill::KeepsTheSpearStanding()
{
	UWorld* World = GetWorld();
	if (!World || !IsActive() || bFreeRepeat || FromWornRows(GroundRecalledWithinMetresStat) <= 0.0f
		|| FromWornRows(GroundRecalledPercentStat) <= 0.0f)
	{
		return false;
	}
	const ACataclysmGroundZone* const Ground =
		NearestGroundLeftBy(Avatar(), UCataclysmSkillLevels::RowThatLevels(this), Destination);
	if (!Ground || Ground->GetLifeSpan() <= 0.0f)
	{
		return false;
	}
	bSpearStands = true;
	SpearStandsAt = Destination;
	World->GetTimerManager().SetTimer(SpearStays, this, &UCataclysmProjectileSkill::SpearStayIsOver, Ground->GetLifeSpan(),
									  /*bLoop=*/false);
	// THE THROW IS OVER, so the user is slowed no longer.
	NoteTheActIsOver();
	return true;
}

void UCataclysmProjectileSkill::PullTheSpearBack()
{
	AActor* Self = Avatar();
	const float WithinCm = AreaFromWornRowsCm(GroundRecalledWithinMetresStat);
	const float Percent = FromWornRows(GroundRecalledPercentStat);
	bSpearStands = false;
	// "WHILE THE SPEAR STANDS" IS WHILE ITS GROUND DOES: gone with its floor, or with a row that lets one ground stand at a time,
	// there is nothing to pull back, and the press does nothing.
	ACataclysmGroundZone* const Ground =
		NearestGroundLeftBy(Self, UCataclysmSkillLevels::RowThatLevels(this), SpearStandsAt);
	if (Self && WithinCm > 0.0f && Percent > 0.0f && Ground && Ground->Covers(SpearStandsAt))
	{
		// THE PULL ENDS FIRST, so it does not draw them back.
		Ground->Destroy();

		const FVector Feet = Self->GetActorLocation();
		TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, SpearStandsAt, WithinCm);
		// THE NEAREST TO THE USER FIRST, so none is stopped by the body of one that has yet to come the same way.
		Caught.Sort([&Feet](const AActor& A, const AActor& B)
		{
			return FVector::DistSquared2D(A.GetActorLocation(), Feet) < FVector::DistSquared2D(B.GetActorLocation(), Feet);
		});
		FCataclysmPullRules Rules;
		Rules.bStaysAPull = true;
		Rules.bOutsideTheHalving = true;
		Rules.bCatchesOthers = Caught.Num() > 1;
		FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::Area();
		Delivery.CritChancePercent = CritChancePercent;
		Delivery.Skill = this;
		Delivery.UseNumber = UseNumber;
		for (AActor* Each : Caught)
		{
			const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Each);
			if (IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each) && !(Creature && Creature->IsBoss()))
			{
				UCataclysmSkillEffects::ApplyPullFrom(Self, Each, Feet, /*DistanceCm=*/0.0f, Rules);
			}
		}
		for (AActor* Each : Caught)
		{
			if (IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each))
			{
				UCataclysmSkillEffects::ApplyHit(Self, Each, Percent, SkillTags, Delivery);
			}
		}
	}
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UCataclysmProjectileSkill::SpearStayIsOver()
{
	bSpearStands = false;
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

const TCHAR* UCataclysmProjectileSkill::ProjectileStaysSecondsStat = TEXT("projectile_stays_seconds");

float UCataclysmProjectileSkill::StaysSeconds() const
{
	// ASKED AS `OrbitMetres` ASKS: with the skill's tags, nought with no row or no user, never below nought.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileStaysSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

void UCataclysmProjectileSkill::LeaveTheLanceAt(ACataclysmProjectile* Shot)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float Seconds = StaysSeconds();
	if (!Self || !World || !Shot || Seconds <= 0.0f)
	{
		return;
	}

	bLanceStands = true;
	LanceStandsAt = Shot->GetActorLocation();

	// DRAWN WHERE IT STANDS: the marker on the floor under it, and the weapon held in the marker where the art exists.
	const ACharacter* Body = Cast<ACharacter>(Self);
	const float FeetZ = Body && Body->GetCapsuleComponent()
		? static_cast<float>(Self->GetActorLocation().Z) - Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: static_cast<float>(Self->GetActorLocation().Z);
	const float FloorBelowCm = FMath::Max(0.0f, static_cast<float>(LanceStandsAt.Z) - FeetZ);
	ACataclysmRecallMarker* Marker = ACataclysmRecallMarker::DrawAt(World, Self, LanceStandsAt, FloorBelowCm, Seconds);
	DrawnLance = Marker;
	if (Marker)
	{
		UCataclysmLodgedWeapon::LodgeIn(Marker, SkillTags, Shot->StartedAt, Seconds);
	}

	World->GetTimerManager().SetTimer(LanceStays, this, &UCataclysmProjectileSkill::LanceStayIsOver, Seconds,
									  /*bLoop=*/false);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' left its lance standing at (%.0f, %.0f) for %.1f seconds."), *SkillName,
		   LanceStandsAt.X, LanceStandsAt.Y, Seconds);
}

bool UCataclysmProjectileSkill::RecallTheLance()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || !bLanceStands)
	{
		return false;
	}

	World->GetTimerManager().ClearTimer(LanceStays);
	bLanceStands = false;
	if (ACataclysmRecallMarker* Marker = DrawnLance.Get())
	{
		Marker->Destroy();
	}
	DrawnLance.Reset();

	// A THROW OF ITS OWN FOR THE ROW'S FERVOUR CAP, accepted 2026-12-14.
	HitFervourOfThisUse = MakeShared<float>(0.0f);
	const FVector To(Self->GetActorLocation().X, Self->GetActorLocation().Y, LanceStandsAt.Z);
	bRecalling = true;
	InFlight = FireOneOfTheUse(Self, LanceStandsAt, To, /*FlightSeconds=*/0.0f);
	if (!InFlight)
	{
		bRecalling = false;
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		return false;
	}
	InFlight->OnFinished.AddUObject(this, &UCataclysmProjectileSkill::OnProjectileFinished);
	++Recalls;
	UE_LOG(LogCataclysm, Log, TEXT("'%s' recalled its lance from (%.0f, %.0f)."), *SkillName, LanceStandsAt.X,
		   LanceStandsAt.Y);
	return true;
}

void UCataclysmProjectileSkill::LanceStayIsOver()
{
	bLanceStands = false;
	if (ACataclysmRecallMarker* Marker = DrawnLance.Get())
	{
		Marker->Destroy();
	}
	DrawnLance.Reset();
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UCataclysmProjectileSkill::OnRackShotFinished(ACataclysmProjectile* Projectile)
{
	// NOTHING ABOUT THE USE: the rack's count or its time ends it (`StopThrowing`), and its landings are counted as each
	// is thrown. Issue #3098.
	if (Projectile)
	{
		FinishOneShot(Projectile);
	}

	// AND A RACK WAITING FOR ITS BOLTS TO LAND ENDS WHEN THE LAST OF THEM HAS (ruling R1 of 2026-12-06). Taken off the
	// list by name, because a finished projectile is still a valid actor until the engine collects it. A kill this
	// bolt made has already been heard, so a bolt it threw again is on the list and the rack waits on for that one.
	RackShotsOfThisUse.Remove(Projectile);
	if (bWaitingForItsBolts && IsActive() && RackShotsInTheAir() == 0 && SecondBurstsPending <= 0)
	{
		bWaitingForItsBolts = false;
		StopThrowing();
	}
}

void UCataclysmProjectileSkill::FinishOneShot(ACataclysmProjectile* Projectile)
{
	if (Projectile)
	{
		// AS PART OF THE USE THAT FIRED IT. See the header. The same figures the skill holds while its use still runs.
		TGuardValue<int32> ItsUse(UseNumber, Projectile->UseNumberItCarries());
		TGuardValue<float> ItsIncrease(LastNextUseIncreasePercent, Projectile->SpentIncreasePercent);
		TGuardValue<float> ItsMore(LastNextUseMoreMultiplier, Projectile->SpentMoreMultiplier);

		// FROM WHERE IT STARTED TO THE FURTHEST IT GOT, which is not
		// necessarily where it was aimed and not where it ended up. A throw
		// stopped by a wall half way burns half the path; one that returns
		// finishes back at the caster and still burns the whole flight.
		//
		// BY THE WAY IT FLEW, CORNERS AND ALL, since 2026-12-21 (issue #3250). A Singularity Well bends a shot and a
		// glance turns it; the straight line between its two ends is ground it never crossed.
		const TArray<FVector> Path = Projectile->PathFlown();
		LeaveGroundForFlight(Path, Projectile->FurthestReached);

		// AND AN EYE OPENS WHERE IT ENDS, WHEN A ROW SAYS SO (Null Bolt, 2026-12-23): a little back along the last piece of its
		// flight, since one that a wall stopped ends on the wall's face, from where the eye might see nobody.
		const FVector Ended = Projectile->GetActorLocation();
		const int32 Before = Path.FindLastByPredicate([&Ended](const FVector& Each) { return !Each.Equals(Ended, 1.0); });
		OpenAnEyeAt(Before == INDEX_NONE ? Ended
										 : Ended + (Path[Before] - Ended).GetClampedToMaxSize(EyeOpensBackCm));

		// AND THE CASTER'S OWN MINIONS ON THE LINE IT FLEW EXPLODE, IF THE ROW SAYS SO. Issue #2885, the Death draft's
		// N3: the Staff's Marrow Lance, "every minion of yours on the line explodes". ONCE, AS IT FINISHES, ALONG THE
		// WHOLE FLIGHT, a judgement of slice DS2: the line is known only now, as the ground's is above, and a lance
		// stopped by a wall detonates nothing beyond it. Its own radius is the line's width, so the circle a shot that
		// stops on its first enemy lands in is the line's far end. ASKED OF EVERY SHOT since the finishing of the Death
		// Cataclysm (2026-11-26); `DetonateOwnMinionsWhere` asks the key, or Lit Fuse.
		//
		// AS ONE OF ITS USE'S DETONATIONS (`DetonationsOfItsUse`, the shotgun stat ruled 2026-12-05): an enemy another
		// projectile of the same fanned use or throw caught in its blasts is not struck by this one's. Null for a
		// projectile fired alone, whose detonation opens its own group.
		{
			TGuardValue<TSharedPtr<FCataclysmStruckOnce>> AsOneOfItsUse(DetonationsStruck,
																	   Projectile->DetonationsOfItsUse);
			// AND NOT FOR A SHARD (DTH-STF-H-3, 2026-12-14): see `ACataclysmProjectile::bDetonatesNoMinions`.
			DetonatedAt.Reset();
			if (!Projectile->bDetonatesNoMinions)
			{
				DetonateOwnMinionsAlongPath(Path, ScaledRadiusCm(), Projectile->StartedFrom.Get());
			}
		}

		// AND THE CURSES ON WHAT IT STRUCK ARE COPIED OUTWARD. The Wand's
		// Malefice: "copying every curse it already carries onto the two nearest
		// enemies". Nothing read `SpreadCurses` before 2026-09-01.
		const TArray<AActor*> Struck = Projectile->StruckEnemies();
		CursesSpread += SpreadCursesFrom(Struck);
		// AND A BASIC ATTACK'S SHOT THAT STRUCK NOBODY GOES OUT WHERE ITS WAY ENDED, for one that has a look for it (the Staff's).
		if (Struck.IsEmpty() && UseEndsAsItsShotsLeave() && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Arrive))
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, Projectile->GetActorLocation(), Projectile->GetActorLocation());
		}

		// AND WHAT ITS CONTACTS PINNED IS BOUND INTO ONE LINE, IF THE ROW SAYS SO, as `HitTargets` binds what a beam
		// pinned. The Spear's Skewer: "the whole line is held together for 4 seconds. Killing any one of them frees the
		// rest." Since 2026-11-17 (issue #2580) a shot with a speed pins what it lands on, one contact at a time, so the
		// line is known only when it finishes.
		// AS THE PLAYER'S ROWS GIVE IT WHEN THE SHOT FINISHES (issue #3098), which may be after its use ended.
		if (UCataclysmShapeParamRows::ListHolds(ParamsNow().OnDeath, TEXT("Release")))
		{
			TArray<AActor*> Line;
			for (const TWeakObjectPtr<AActor>& One : Projectile->PinnedAlongItsFlight)
			{
				if (AActor* Held = One.Get())
				{
					Line.Add(Held);
				}
			}
			if (UCataclysmPinnedLine::BindTogether(Line) > 1 && Avatar())
			{
				const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
				FCataclysmSkillVisuals::BeginHeldLine(*Avatar(), Line, LooksAs(), TypeItsEffectsAreDrawnAs(), MakeArrayView(&Pin, 1));
			}
		}

		// AND THE AXE STAYS IN WHAT IT HIT, if the row says so. The Axe's
		// Harrower: "the axe stays where it lands. When that enemy dies it tears
		// free and buries itself in the nearest living enemy within 10 meters."
		//
		// BURIED IN WHAT IT STRUCK, not where it stopped. A throw that hit
		// nothing leaves no axe, which is what "buries itself in an enemy"
		// means.
		//
		// ONE AXE, IN THE LAST ENEMY IT TOUCHED, when a row gave the throw its bounces. Ruled 2026-10-07:
		// "the axe stays where it lands" is where it finally stops, once, and not at each glance.
		if (Projectile->bKeepsItsBlast)
		{
			TArray<AActor*> LastOnly;
			if (AActor* Last = Projectile->LastEnemyTouched())
			{
				LastOnly.Add(Last);
			}
			BuryInStruck(LastOnly);
		}
		else
		{
			BuryInStruck(Struck);
		}

		// AND A WEAPON THAT STRUCK NOBODY COMES BACK TO THE THROWER, WHEN A ROW SAYS SO: "With no enemy in reach, your
		// Hungering Soul returns to you and lodges in the next enemy you hit" (DTH-WND-H-4, 2026-12-14). Only for a row
		// that buries its weapon, from where the throw stopped. See `ProjectileSoulReturnsStat`.
		if (Struck.IsEmpty() && Params.OnDeathRangeCm > 0.0f
			&& UCataclysmShapeParamRows::ListHolds(Params.OnDeath, TEXT("Leap")) && SoulReturnsWithRows())
		{
			if (AActor* Self = Avatar())
			{
				FCataclysmReturningWeapon Back;
				Back.RangeCm = Params.OnDeathRangeCm;
				Back.DamagePercent = GetDamagePercent();
				Back.bBurns = Params.bBurns;
				Back.SkillTags = SkillTags;
				Back.CastBy = FreeRepeatCastBy;
				Back.SkillRow = UCataclysmSkillLevels::RowThatLevels(this);
				Back.SkillName = SkillName;
				Back.KillFervour = Params.KillFervour;
				Back.StatedAilment = Params.Ailment;
				Back.SplitHosts = SplitHostsWithRows();
				Back.SplitLessPercent = SplitLessPercentWithRows();
				Back.MostAtOnce = MostBuriedAtOnceWithRows();
				UCataclysmWaitingWeapon::ReturnTo(Self, Projectile->GetActorLocation(), Back);
			}
		}
	}
}

int32 UCataclysmProjectileSkill::SpreadCursesFrom(const TArray<AActor*>& Struck)
{
	if (Params.SpreadCurses <= 0 || Struck.IsEmpty())
	{
		return 0;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	const float ReachCm = Params.RangeCm > 0.0f ? ScaledRangeCm() : ScaledRadiusCm();
	const FName Type = DamageTypeName();

	int32 Applied = 0;
	for (AActor* Cursed : Struck)
	{
		if (!IsValid(Cursed))
		{
			continue;
		}

		// NEAREST TO THE CURSED ENEMY, which `FindEnemiesInSphere` answers in
		// order. Searched around that enemy rather than around the caster,
		// because the curse spreads outward from the creature carrying it.
		TArray<AActor*> Nearby = UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, Cursed->GetActorLocation(), ReachCm);

		// NOT BACK ONTO THE ONE IT CAME FROM, and not onto anything the bolt
		// already struck: those carry the curse already, and re-applying would
		// refresh a duration the row says nothing about.
		Nearby.RemoveAll([&Struck](AActor* One)
		{
			return Struck.Contains(One);
		});

		if (Nearby.Num() > Params.SpreadCurses)
		{
			Nearby.SetNum(Params.SpreadCurses);
		}

		if (const int32 Copied = UCataclysmSkillEffects::CopyDebuffsTo(Self, Cursed, Nearby, Type); Copied > 0)
		{
			Applied += Copied;
			for (const AActor* One : Nearby)
			{
				DrawItsOwnEffects(ECataclysmVisualMoment::HandedOn, Cursed->GetActorLocation(), One->GetActorLocation(), One);
			}
		}
	}

	return Applied;
}

float UCataclysmProjectileSkill::SecondsLeftOnTheRack() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(RackTimer)
		? World->GetTimerManager().GetTimerRemaining(RackTimer)
		: 0.0f;
}

bool UCataclysmProjectileSkill::ThrowsRepeatedly() const
{
	return Params.Count > 1 && Params.Interval > 0.0f;
}

float UCataclysmProjectileSkill::SecondsBetweenThrows() const
{
	const float Stated = FMath::Max(Params.Interval, 0.0f);
	if (!Params.bScalesWithAttackSpeed || Stated <= 0.0f)
	{
		return Stated;
	}
	return UCataclysmBasicAttack::ScaledInterval(Stated, RackAttackSpeedRatio());
}

float UCataclysmProjectileSkill::RackAttackSpeedRatio() const
{
	if (!Params.bScalesWithAttackSpeed)
	{
		return 1.0f;
	}

	// A RATIO OF THE CHARACTER'S RATE NOW TO ITS WEAPON'S, since 2026-12-14 (attack speed's intervals). Until then the
	// stated interval was divided by the rate itself, on a baseline of one attack a second, so an axe's 1.25 threw
	// Butcher's Bill a quarter faster than a sword's 1.0 with nothing raising either. Now an unbuffed character throws
	// at the stated interval on every weapon, and only what raises or lowers its rate moves it. The paragraphs below
	// are how the rate is read, unchanged.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	if (!Asking)
	{
		return 1.0f;
	}

	// ASKED OF THE STAT LINE WITH THIS SKILL'S TAGS, THE ATTRIBUTE THE FALLBACK. Issue #2233, ruled 2026-10-23: the
	// rule every other skill-stat lookup follows, and the one the basic attack's `SecondsBetweenSwingsFor` follows
	// with no tags. The attribute is worked out with no state, so a row raising attack speed under a condition or by
	// a scale never reached a rack until this asked. With nothing recorded for the stat -- every enemy, every test
	// fighter, a player before its first refresh -- the answer is the attribute, as before.
	//
	// ONCE PER RACK, ALSO RULED: `BeginEmptyingTheRack` is the one caller, and the interval and the rack's ceiling
	// are set from it when the rack starts. A condition that stops partway leaves the pace where it started.
	//
	// AND WHAT CRIPPLE LEAVES OF THE RATE, FOR A PLAYER CHARACTER, as a swing's is. Issue #2273. AND WHAT WITHER
	// LEAVES, multiplied with it as a separate slow. Issue #1722. Both through the one helper the basic attack's swing
	// uses, `UCataclysmBasicAttack::AttackSpeedAfterSlows`, which also honours Relentless's "Your Movement Speed and
	// Attack Speed cannot be reduced by any effect" (the Ravager tree rework of 2026-11-24). An ability system this
	// project did not make carries no stat line and no flag, so it throws at the stated interval.
	//
	// A character with no weapon equipped has no attack speed at all, and the ratio is one: the stated interval is the
	// right answer rather than an infinite one.
	return UCataclysmBasicAttack::AttackSpeedRatioFor(Asking, SkillTags, Avatar());
}

AActor* UCataclysmProjectileSkill::NextThrowTarget()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}

	// ASKED AFRESH FOR EVERY THROW. A rack empties over ten seconds and the
	// enemies move and die during it, so a list gathered once would go on
	// throwing at corpses and at places nobody is standing any more.
	//
	// WITHIN RANGE OF WHERE THE USE IS CAST, ruled 2026-10-14: a gadget's copy throws from the gadget.
	const TArray<AActor*> InRange = UCataclysmTargeting::FindEnemiesInSphere(
		GetWorld(), Self, CastOrigin(), ScaledRangeCm());
	if (InRange.IsEmpty())
	{
		return nullptr;
	}

	// `Furthest` is the reverse of the nearest-first order the search answers in.
	if (Params.TargetMode.Equals(TEXT("Furthest"), ESearchCase::IgnoreCase))
	{
		return InRange.Last();
	}

	// `Nearest`, and anything the row does not name, takes the first.
	if (!Params.TargetMode.Equals(TEXT("All"), ESearchCase::IgnoreCase))
	{
		return InRange[0];
	}

	// `All` MEANS SPREAD ACROSS THEM RATHER THAN HIT THEM ALL AT ONCE. Butcher's
	// Bill throws "at every enemy within 10 meters" over ten seconds, one axe at
	// a time, so each throw takes the next in turn and the rack covers the group.
	// The index is kept rather than recomputed because the list changes as
	// enemies die, and a modulo over a shrinking list still walks all of it.
	const int32 Pick = NextTargetIndex % InRange.Num();
	++NextTargetIndex;
	return InRange[Pick];
}

bool UCataclysmProjectileSkill::ThrowOne()
{
	// THE COUNT IS A LIMIT AND NOT A TARGET. Stopping the timer is not
	// enough on its own: `ThrowOne` is public so a test can drive a rack
	// without waiting, and a caller asking for one more after the rack is
	// empty must get nothing. A test caught it, at five throws from a row
	// stating four.
	//
	// AND WHAT KILLS HAVE ADDED, for a row raising `RackThrowsAddedByKillsStat` (None Spared, DTH-XB-U-1). Nought
	// with no row, so the limit is the row's `Count` as it was.
	// A HELD RACK HAS NO COUNT (DEM-AXE-U-5): it throws until the key comes up.
	if (!bHeldRackThisUse && Params.Count > 0 && ThrowsMade >= ThrowsThisUse())
	{
		return false;
	}

	// A RACK THAT SCATTERS OVER A MARKED AREA THROWS AT THE AREA, NOT AT AN ENEMY (slice WS3, Artillery Barrage), and
	// so throws whether or not anything is in reach.
	if (Params.ScatterRadiusCm > 0.0f)
	{
		return ThrowOneAtTheMarkedArea();
	}

	AActor* Self = Avatar();
	AActor* Target = NextThrowTarget();
	if (!Self || !Target)
	{
		// Nothing left in reach. The rack keeps its remaining axes rather than
		// throwing them at the floor, and the timer below brings it back when
		// something walks into range.
		return false;
	}

	// FROM WHERE THE CHARACTER IS NOW, not from where the rack started. Ten
	// seconds is long enough to walk across a room.
	//
	// OR FROM WHERE THE USE IS CAST, when a free start was given another place: a gadget's copy throws its rack
	// from the gadget, which does not move. Ruled 2026-10-14.
	//
	// EACH LATER AXE OF A HELD RACK PAYS ITS OWN PRICE AS IT IS THROWN, the first having been paid by the use's commit
	// (DEM-AXE-U-5). After the target is found, so an axe with nothing to throw at costs nothing. One that cannot be
	// paid for ends the rack.
	if (bHeldRackThisUse && ThrowsMade > 0 && !PayForAHeldThrow())
	{
		StopThrowing();
		return false;
	}
	const FVector From = CastOrigin();
	const FVector Aim = Target->GetActorLocation();
	const ACataclysmProjectile* const Axe = LooseOneThrow(Self, From, Aim);

	++ThrowsMade;
	++Landings;

	// AND THE BODY THROWS IT (2026-12-23): in the time to the next at most, so that a faster rack is thrown faster. NOT WHILE ANOTHER SKILL IS
	// IN USE: a rack keeps none waiting, and each of its throws would cut that one's movement short.
	if (ItsBodyIsFree())
	{
		MakeItsOwnMovement(ECataclysmMovementPart::Again, FMath::Min(SecondsBetweenThrows() * OneThrowRunsIntoTheNext, OneThrowTakesSeconds));
	}

	if (!Axe)
	{
		// No speed stated, so it arrives at once. No shipped rack states no speed and no `ScatterRadius`, so this is a
		// guard rather than a case.
		//
		// THROUGH `HitTargets`, AS EVERY OTHER BLOW A SKILL DEALS AT ONCE, and the row's named effects after it, as
		// `ThrowOneAtTheMarkedArea` lays them. Issue #3098, ruled by the coordinating session 2026-12-05: until then this
		// called `ApplyHit` by hand, which paid the Fervour, told the running buffs and let Chorus repeat it (issues #1515
		// and #1938) and laid nothing else: no `Burn=1`, no stated ailment or War mark, no forced movement or shove, no
		// named effect, and no critical strike chance of the skill's own. `HitTargets` does all of those and the first
		// three; it measures from `FreeRepeatOrigin`, which is `CastOrigin` when a free start was given a place, and the
		// gadget a blow names is the use's `FreeRepeatCastBy`, which `ApplyHit` reads while the use runs.
		const TArray<AActor*> Struck{Target};
		HitTargets(Struck);
		if (BlowLandedOn(Target))
		{
			ApplyNamedEffectsTo(Target);
		}
	}

	if (!bHeldRackThisUse && ThrowsMade >= ThrowsThisUse())
	{
		EndTheRackOrWaitForItsBolts();
	}
	return true;
}

ACataclysmProjectile* UCataclysmProjectileSkill::LooseOneThrow(AActor* Self, const FVector& From, const FVector& Aim)
{
	// AS MANY AS ONE THROW HAS, FANNED ROUND THE AIM AS A SINGLE THROW'S ARE (issue #3098, `ProjectilesOfOneThrow`). One
	// for a user with no row, and `FanAim` then answers the aim itself, so that throw is what it was before. THEY SHARE ONE
	// RECORD OF WHICH FIRST LANDED ON EACH ENEMY, made for this throw alone, so one enemy is landed on by at most one
	// projectile of a throw (R4 of 2026-10-12, kept by the owner on 2026-12-05) and the next throw may strike it again,
	// as a rack always has.
	//
	// UNLESS THE SKILL CAN SHOTGUN, as a fanned use (`CanShotgun`, the shotgun stat ruled 2026-12-05). AND ONE RECORD OF
	// WHOM THE THROW'S DETONATIONS HAVE STRUCK, as a fanned use's (`DetonationsOfItsUse`).
	const int32 ShotsThisThrow = ProjectilesOfOneThrow();
	const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> LandedOn = ShotsThisThrow > 1
		? MakeShared<TMap<TWeakObjectPtr<AActor>, int32>>()
		: TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>>();
	const bool bThrowShotguns = ShotsThisThrow > 1 && CanShotgun();
	const TSharedPtr<FCataclysmStruckOnce> BlastsOfTheThrow =
		ShotsThisThrow > 1 ? NewGroupRecord() : TSharedPtr<FCataclysmStruckOnce>();
	// ONE THAT PIERCES FLIES THE SKILL'S WHOLE RANGE when each is thrown at the nearest enemy (Restless Spirits and Shard Rain, 2026-12-23).
	// The owner, 2026-12-02: "Every straight-flying player projectile flies its full range in the aimed direction, piercing ones
	// included". It ended at that enemy, with nobody nearer in its way, so "Spells pierce through all enemies in their path" did
	// nothing for them. A skill that throws at every enemy in turn keeps its end: None Spared's row says "every enemy between you
	// and the enemy each is loosed at".
	FVector To = Aim;
	if (PierceWithRows() > 0 && Params.TargetMode.Equals(TEXT("Nearest"), ESearchCase::IgnoreCase) && FliesItsWholeRangeWithRows())
	{
		const FVector Along = (Aim - From).GetSafeNormal2D();
		To = Along.IsNearlyZero() ? Aim : FVector(From.X, From.Y, Aim.Z) + Along * ScaledRangeCm();
	}
	ACataclysmProjectile* Axe = nullptr;
	for (int32 Index = 0; Index < ShotsThisThrow; ++Index)
	{
		// THROUGH `FireOneOfTheUse`, AS EVERY PROJECTILE OF A USE IS FIRED. It tells the axe where its use was cast from
		// and BY WHOM: A RACK'S LAST AXES LAND AFTER THE USE HAS ENDED, and are still a skill gadget's (ruled 2026-10-16,
		// stack 2). AND THE USE'S RECORD OF THE FERVOUR PAID FOR ENEMIES HIT, so a rack's cap a cast is the rack's: null
		// for a throw a test made with no use begun, whose axe then counts its own (issue #2885, N19). AND EACH AXE OF A
		// RACK GLANCES AS A SINGLE THROW DOES, when the row states bounces or a row of the user's adds them: "Projectiles
		// ricochet 1-4 times" names no kind of projectile (ruled 2026-10-07). No designed rack states bounces, so nothing
		// changes for a user with no row. AND IT SPLITS, if a row gives the skill a split (2026-12-09).
		ACataclysmProjectile* Shot = FireOneOfTheUse(
			Self, From, FanAim(From, To, FanDegreesFor(Index, ShotsThisThrow)), /*FlightSeconds=*/0.0f);
		if (!Shot)
		{
			// THE FIRST REFUSED IS THE THROW WITH NO SPEED, answered below; a later one the world refused to spawn, and
			// the throw goes on with the ones it has.
			if (Index == 0)
			{
				break;
			}
			continue;
		}
		if (LandedOn.IsValid())
		{
			Shot->JoinsAUse(LandedOn, Index);
			Shot->bShotguns = bThrowShotguns;
			Shot->DetonationsOfItsUse = BlastsOfTheThrow;
		}

		// AND WHAT IT LEAVES WHEN IT STOPS, as a single throw's projectile leaves it (issue #3098): `OnRackShotFinished`
		// runs `FinishOneShot` and nothing about the use. Thirty axes are in the air at once and the ability must not end
		// when the first of them lands; what ends it is the count or the rack's own time, below.
		Shot->OnFinished.AddUObject(this, &UCataclysmProjectileSkill::OnRackShotFinished);
		// AND IT IS COUNTED AS THIS USE'S WHILE IT FLIES, so a rack with a kill cap can wait for it to land (ruling R1
		// of 2026-12-06). Nothing reads the list for a rack with no cap.
		RackShotsOfThisUse.Add(Shot);
		if (!Axe)
		{
			Axe = Shot;
		}
	}
	return Axe;
}

void UCataclysmProjectileSkill::ThrowTick()
{
	// A GADGET DESTROYED IN THE MIDDLE ENDS THE RACK IT WAS THROWING, as it ends a strike's copy.
	if (ItsGadgetIsGone())
	{
		StopThrowing();
		return;
	}
	ThrowOne();
}

const TCHAR* UCataclysmProjectileSkill::RackGathersWhileHeldStat = TEXT("rack_gathers_while_held");

bool UCataclysmProjectileSkill::GathersWhileHeld() const
{
	return !bFreeRepeat && ThrowsRepeatedly() && Params.Count > 0 && FromWornRows(RackGathersWhileHeldStat) > 0.0f;
}

void UCataclysmProjectileSkill::GatherOne()
{
	if (ThrowsGathered < Params.Count)
	{
		++ThrowsGathered;
	}
	if (ThrowsGathered >= Params.Count)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(ThrowTimer);
		}
	}
}

void UCataclysmProjectileSkill::LooseTheGathered()
{
	AActor* Self = Avatar();
	if (!bGathering || !IsActive())
	{
		return;
	}
	bGathering = false;
	if (Self)
	{
		const FVector From = CastOrigin();
		const FVector Aimed = AimPoint();
		const AActor* Target = nullptr;
		for (const AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, From, ScaledRangeCm()))
		{
			if (!UCataclysmSkillEffects::IsDead(Each)
				&& (!Target || FVector::DistSquared2D(Each->GetActorLocation(), Aimed)
								   < FVector::DistSquared2D(Target->GetActorLocation(), Aimed)))
			{
				Target = Each;
			}
		}
		FVector Way = (Aimed - From) * FVector(1.0, 1.0, 0.0);
		Way = Way.IsNearlyZero(1.0) ? Self->GetActorForwardVector().GetSafeNormal2D() : Way.GetSafeNormal();
		const FVector Aim = Target ? Target->GetActorLocation() : From + Way * ScaledRangeCm();

		// EACH FROM ITS OWN PLACE IN THE RING THEY GATHERED IN, on the user's side of every wall.
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(CataclysmGatheredShards), /*bInTraceComplex=*/false, Self);
		const int32 Gathered = ThrowsGathered;
		for (int32 Index = 0; Index < Gathered; ++Index)
		{
			const FVector Place = From
				+ Way.RotateAngleAxis(360.0f * (Index + 0.5f) / Gathered, FVector::UpVector) * GatheredRingCm;
			FHitResult Wall;
			const bool bBehindAWall = GetWorld()->LineTraceSingleByChannel(Wall, From, Place, ECC_Visibility, Sight);
			LooseOneThrow(Self, bBehindAWall ? From : Place, Aim);
			++ThrowsMade;
			++Landings;
		}
		UE_LOG(LogCataclysm, Log, TEXT("'%s' loosed %d gathered throws at %s."), *SkillName, Gathered, *GetNameSafe(Target));
	}
	ThrowsGathered = 0;
	StopThrowing();
	TheHeldBlowIsOut();
}

void UCataclysmProjectileSkill::BeginEmptyingTheRack()
{
	ThrowsMade = 0;
	NextTargetIndex = 0;
	TrapsLeftThisUse = 0;
	SecondBurstsThisUse = 0;
	SecondBurstsPending = 0;
	ThrowsAddedByKills = 0;
	bWaitingForItsBolts = false;
	RackShotsOfThisUse.Reset();

	// ONE THAT GATHERS ITS THROWS UNTIL THE KEY COMES UP (Shard Rain, 2026-12-23). See `RackGathersWhileHeldStat`.
	ThrowsGathered = 0;
	bGathering = GathersWhileHeld();
	if (bGathering)
	{
		HoldTheBlowBack();
		bHeldRackThisUse = false;
		RackKillCap = 0;
		UWorld* World = GetWorld();
		GatherOne();
		if (!World || bKeyReleasedThisUse)
		{
			LooseTheGathered();
			return;
		}
		const float Every = SecondsBetweenThrows();
		World->GetTimerManager().SetTimer(ThrowTimer, this, &UCataclysmProjectileSkill::GatherOne, Every, /*bLoop=*/true, Every);
		return;
	}

	// THE MOST BOLTS KILLS MAY ADD TO THIS USE, read once as the rack starts, and the deaths heard while it is open
	// when that is above nought: None Spared's skill enchantment (DTH-XB-U-1, ruled 2026-12-06). A rack with no row
	// binds nothing and ends as it did before. A HELD RACK (DEM-AXE-U-5) has no count and no time limit, and kills add
	// nothing to it.
	bHeldRackThisUse = HeldRackManaPerThrow(GetAbilitySystemComponentFromActorInfo()) > 0.0f;
	RackKillCap = bHeldRackThisUse ? 0 : RackThrowsAddedByKillsCap();

	// MORE THROWS IN THE SAME LENGTH WITH MORE ATTACK SPEED (attack speed's intervals, ruled 2026-12-13 and
	// 2026-12-14): the row's `Count` times how much faster than its weapon the character throws, rounded down with the
	// spin's hair, and never below one. Read once, here. A held rack has no count and only throws faster.
	// READ AHEAD WHEN THE POINTS WERE CHOSEN AHEAD (`BeginChoosingAhead`), so the throws keep the bolts' schedule.
	RackCountThisUse = LeadCount != INDEX_NONE
		? LeadRackCount
		: Params.Count > 0
		? FMath::Max(1, FMath::FloorToInt(static_cast<float>(Params.Count) * RackAttackSpeedRatio() + 1.0e-3f))
		: Params.Count;
	if (RackKillCap > 0)
	{
		if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
		{
			Events->OnDeath.Remove(RackDeathHandle);
			RackDeathHandle = Events->OnDeath.AddUObject(this, &UCataclysmProjectileSkill::OnSomeoneDiedDuringTheRack);
		}
	}

	// THE FIRST GOES AT ONCE, so a skill with a long interval is not silent for
	// a third of a second after the button was pressed.
	ThrowOne();
	if (!bHeldRackThisUse && ThrowsMade >= ThrowsThisUse())
	{
		return;
	}

	// A RACK ENDED BY ITS OWN FIRST THROW IS NOT EMPTIED. Ruled 2026-10-08, and
	// the same guard `UCataclysmStrikeSkill` makes before it starts a spin: a
	// throw with no speed lands at once, a blow can come back on the caster
	// before it returns, and under `hit_taken_cancels_skills` that ends this
	// skill there and then. The timers below would then be set on a skill that
	// is over.
	if (!IsActive())
	{
		return;
	}

	// A TAP THROWS ONE AXE: a held rack whose key came up before it started ends after its first throw (DEM-AXE-U-5).
	if (bHeldRackThisUse && bKeyReleasedThisUse)
	{
		StopThrowing();
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		StopThrowing();
		return;
	}

	const float Interval = LeadCount != INDEX_NONE ? LeadInterval : SecondsBetweenThrows();
	World->GetTimerManager().SetTimer(
		ThrowTimer, this, &UCataclysmProjectileSkill::ThrowTick,
		Interval, /*bLoop=*/true, /*InFirstDelay=*/Interval);

	// AND A CEILING ON HOW LONG THE RACK MAY TAKE: the row's `Duration`, whatever the attack speed. The count ends
	// the rack first -- thirty axes at 0.2664 seconds, the first at once, end at 7.73 inside the stated 8, and a faster
	// character throws more of them at a shorter interval in the same 8 -- so this only bites when there was nothing to
	// throw at for part of it, or when `UCataclysmBasicAttack::FastestSwingSeconds` holds the interval up. Until
	// 2026-12-14 it was scaled with the interval, because the count was fixed and a faster character emptied the rack
	// sooner. A HELD RACK HAS NO CEILING (DEM-AXE-U-5).
	if (Params.Duration > 0.0f && !bHeldRackThisUse)
	{
		// ENDED AS THE COUNT ENDS IT: at once with no kill cap, or by waiting for the bolts in the air with one.
		World->GetTimerManager().SetTimer(
			RackTimer, this, &UCataclysmProjectileSkill::EndTheRackOrWaitForItsBolts,
			Params.Duration, /*bLoop=*/false);
	}
}

const TCHAR* UCataclysmProjectileSkill::RackHeldManaPerThrowStat = TEXT("rack_held_mana_per_throw");

float UCataclysmProjectileSkill::HeldRackManaPerThrow(const UAbilitySystemComponent* AbilitySystem) const
{
	const UCataclysmAbilitySystemComponent* Mine = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Mine || !ThrowsRepeatedly())
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, Mine->StatForSkill(FName(RackHeldManaPerThrowStat), SkillTags, 0.0f));
}

float UCataclysmProjectileSkill::ManaCostInPlaceOfTheRows(const UAbilitySystemComponent* AbilitySystem) const
{
	const float PerThrow = HeldRackManaPerThrow(AbilitySystem);
	return PerThrow > 0.0f ? PerThrow : -1.0f;
}

void UCataclysmProjectileSkill::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
											  const FGameplayAbilityActorInfo* ActorInfo,
											  const FGameplayAbilityActivationInfo ActivationInfo) const
{
	// A HELD RACK'S COOLDOWN STARTS WHEN IT ENDS (DEM-AXE-U-5, Q2), however it ends: put off here, at the commit, and
	// started by `EndAbility`.
	if (!bStartingTheCooldownAtTheEnd
		&& HeldRackManaPerThrow(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr) > 0.0f)
	{
		bCooldownWaitsForTheEnd = true;
		return;
	}
	Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo);
}

void UCataclysmProjectileSkill::InputReleased(const FGameplayAbilitySpecHandle Handle,
											  const FGameplayAbilityActorInfo* ActorInfo,
											  const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);
	bKeyReleasedThisUse = true;
	// A HELD RACK ENDS WHEN ITS KEY COMES UP (DEM-AXE-U-5). Every other rack, and every other projectile skill, does not
	// hear the key.
	if (bHeldRackThisUse && IsActive())
	{
		StopThrowing();
	}
	// AND ONE THAT GATHERED LOOSES WHAT IT HAS (Shard Rain, 2026-12-23).
	LooseTheGathered();
}

void UCataclysmProjectileSkill::InputPressed(const FGameplayAbilitySpecHandle Handle,
											 const FGameplayAbilityActorInfo* ActorInfo,
											 const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	// ANOTHER FRAME OF THE PRESS THAT THREW IT, while the key has not come up, is not a second press.
	if (!bKeyReleasedThisUse)
	{
		return;
	}

	// A STANDING LANCE IS RECALLED (DTH-SPR-S-1, 2026-12-14). See `ProjectileStaysSecondsStat`.
	if (bLanceStands)
	{
		bKeyReleasedThisUse = false;
		RecallTheLance();
		return;
	}

	// AND A STANDING SPEAR IS PULLED BACK (Axis, 2026-12-23). See `GroundRecalledWithinMetresStat`.
	if (bSpearStands)
	{
		bKeyReleasedThisUse = false;
		PullTheSpearBack();
		return;
	}

	// A THROWN WEAPON STILL OUT IS GONE TO (DTH-DAG-S-2, 2026-12-14). See `ProjectileRecastGoesToItStat`.
	if (InFlight && !bRecalling && FiredThisUse.Num() == 1 && RecastGoesToIt())
	{
		bKeyReleasedThisUse = false;
		GoToTheShot();
	}
}

bool UCataclysmProjectileSkill::PayForAHeldThrow()
{
	UAbilitySystemComponent* Paying = GetAbilitySystemComponentFromActorInfo();
	const float Price = HeldRackManaPerThrow(Paying);
	if (!Paying || Price <= 0.0f)
	{
		return Paying != nullptr;
	}
	// FROM THE POOL A COST WOULD BE PAID FROM, at the amount that pool answers, as `ApplyCost` pays.
	float Charged = Price;
	const FGameplayAttribute Pool = PoolPaying(Paying, Price, &Charged);
	if (!Pool.IsValid())
	{
		return false;
	}
	// FROM HEALTH IT IS A HEALTH COST, as the press's own is, and nothing while The Last Drop makes those nothing. The owner's
	// Masochist tree edit of 2026-12-21, change 11. ITS AXE CARRIES THE PRESS'S FIGURE of what the skill cost
	// (`LastHealthCostPercentOfMaximum`), as every axe of the rack does, so that is not written here.
	if (Pool == UCataclysmVitalAttributeSet::GetHealthAttribute())
	{
		if (!HealthCostIsSuppressed(Paying))
		{
			TakeHealthCost(Paying, Charged);
		}
		return true;
	}
	Paying->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -Charged);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' paid %.1f for a held throw."), *SkillName, Charged);
	return true;
}

const TCHAR* UCataclysmProjectileSkill::RackThrowsAddedByKillsStat = TEXT("rack_throws_added_by_kills");

int32 UCataclysmProjectileSkill::RackThrowsAddedByKillsCap() const
{
	// `GetCurrentActorInfo`, for the reason `BouncesWithRows` gives. NO BASE: nought with no row.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Stated = Mine ? Mine->StatForSkill(FName(RackThrowsAddedByKillsStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0, FMath::FloorToInt(Stated + KINDA_SMALL_NUMBER));
}

int32 UCataclysmProjectileSkill::RackShotsInTheAir() const
{
	int32 InTheAir = 0;
	for (const TWeakObjectPtr<ACataclysmProjectile>& Shot : RackShotsOfThisUse)
	{
		if (Shot.IsValid())
		{
			++InTheAir;
		}
	}
	return InTheAir;
}

void UCataclysmProjectileSkill::EndTheRackOrWaitForItsBolts()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThrowTimer);
		World->GetTimerManager().ClearTimer(RackTimer);
	}

	// A RACK WITH A KILL CAP STAYS OPEN WHILE ITS BOLTS FLY, the coordinating session's ruling R1 of 2026-12-06: a bolt
	// still in the air when the last is thrown may kill, and that kill throws again. A rack with no cap ends here, as it
	// always has: its bolts in the air fly on and land after the use has ended.
	// AND A RACK WITH SECOND BURSTS STILL TO STRIKE STAYS OPEN FOR THEM (WAR-XB-U-3, `SecondBurstsPending`).
	if (IsActive() && ((RackKillCap > 0 && RackShotsInTheAir() > 0) || SecondBurstsPending > 0))
	{
		bWaitingForItsBolts = true;
		return;
	}

	StopThrowing();
}

void UCataclysmProjectileSkill::OnSomeoneDiedDuringTheRack(const FCataclysmDeathNotice& Notice)
{
	// THIS RACK'S KILL AND NO OTHER'S: the skill object that dealt the killing blow, which two racks of one use do not
	// share (ruling (a) of 2026-12-06 on "Your ultimate ability applies its effect twice"). A bolt's blow and a damage
	// over time tick it laid both name it (ruling R2). AND ONLY WHILE THE USE IS OPEN, up to the cap read at its start.
	if (!IsActive() || Notice.KillingSkill != this || ThrowsAddedByKills >= RackKillCap)
	{
		return;
	}

	++ThrowsAddedByKills;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// EACH ADDED BOLT LENGTHENS THE RACK'S CEILING BY ONE INTERVAL (approved 2026-12-06), so the time the row states is
	// not what cuts the added bolts off.
	const float Interval = SecondsBetweenThrows();
	FTimerManager& Timers = World->GetTimerManager();
	if (Timers.IsTimerActive(RackTimer))
	{
		Timers.SetTimer(RackTimer, this, &UCataclysmProjectileSkill::EndTheRackOrWaitForItsBolts,
						Timers.GetTimerRemaining(RackTimer) + Interval, /*bLoop=*/false);
	}

	// A RACK STILL THROWING THROWS THE ADDED BOLT IN ITS TURN, on its running timer. A RACK WAITING FOR ITS BOLTS TO
	// LAND THROWS IT NOW (ruling R1), and goes back to throwing on its timer if more are owed than that one.
	if (!bWaitingForItsBolts)
	{
		return;
	}
	bWaitingForItsBolts = false;
	ThrowOne();
	if (!IsActive() || bWaitingForItsBolts || ThrowsMade >= ThrowsThisUse())
	{
		return;
	}
	// MORE OWED, OR NOTHING IN REACH TO THROW THE ADDED ONE AT: the timer comes back for it, and a ceiling ends the use
	// if nothing walks into reach. ONE INTERVAL FOR EACH THROW STILL OWED AND ONE MORE, the slack the row's own figures
	// leave (twelve bolts at 0.125 seconds, the first at once, end at 1.375 inside the stated 1.5), so the ceiling does
	// not fall on the same instant as the last throw it allows.
	Timers.SetTimer(ThrowTimer, this, &UCataclysmProjectileSkill::ThrowTick, Interval, /*bLoop=*/true,
					/*InFirstDelay=*/Interval);
	if (!Timers.IsTimerActive(RackTimer))
	{
		Timers.SetTimer(RackTimer, this, &UCataclysmProjectileSkill::EndTheRackOrWaitForItsBolts,
						Interval * (ThrowsThisUse() - ThrowsMade + 1), /*bLoop=*/false);
	}
}

void UCataclysmProjectileSkill::StopThrowing()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThrowTimer);
		World->GetTimerManager().ClearTimer(RackTimer);
	}

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' emptied its rack: %d thrown."),
		*SkillName, ThrowsMade);

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

void UCataclysmProjectileSkill::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// A RACK CUT SHORT THROWS NOTHING MORE, BY NAME. Ruled 2026-10-08.
	// `ThrowTimer` throws the next axe of a rack and `RackTimer` closes it when
	// its time is up; Butcher's Bill is the one row that has either.
	//
	// THE ENGINE CLEARS THEM AS WELL, as `UCataclysmStrikeSkill::EndAbility`
	// says of its own, and this does not lean on that. An ordinary end is
	// `StopThrowing`, which has cleared both already.
	//
	// THE AXES ALREADY THROWN FLY ON. Each is an actor of its own and nothing
	// here reaches it. `FlightTimer` is declared and never set, so there is
	// nothing of it to clear.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThrowTimer);
		World->GetTimerManager().ClearTimer(RackTimer);
		// AND A RELEASE STILL WAITING OUT ITS `CastDelay` (slice WS3): a use ended or cancelled during its delay resolves
		// nothing at the point it marked.
		World->GetTimerManager().ClearTimer(CastDelayTimer);
		// AND A STANDING LANCE'S WAIT (DTH-SPR-S-1, 2026-12-14): however the use ends, the lance goes with it.
		World->GetTimerManager().ClearTimer(LanceStays);
		World->GetTimerManager().ClearTimer(SpearStays);
		// AND A STRAIGHT-UP SHOT'S FALL NOT YET STARTED (WAR-2HXB-U-5, 2026-12-14).
		World->GetTimerManager().ClearTimer(FallTimer);
		World->GetTimerManager().ClearTimer(LeadTimer);
	}
	// A SHOT SEEN FALLING FOR A USE THAT WAS CANCELLED IS TAKEN AWAY, as the release it showed never resolves. One that
	// landed with its release is let go: the use ends as it lands.
	if (bWasCancelled)
	{
		if (ACataclysmProjectile* Falling = FallingShot.Get())
		{
			Falling->Destroy();
		}
	}
	FallingShot.Reset();
	bSpearStands = false;

	// A BOLT CHOSEN AHEAD THAT IS STILL FALLING HAS NO THROW TO MEET: the rack ended first (cancelled, its time run, or a
	// held key up). Taken away, as a cancelled straight-up shot is. One whose throw was made has landed with it.
	for (const TWeakObjectPtr<ACataclysmProjectile>& Each : LeadBolts)
	{
		if (ACataclysmProjectile* Bolt = Each.Get(); Bolt && !Bolt->bFinished && !Bolt->IsActorBeingDestroyed())
		{
			Bolt->Destroy();
		}
	}
	LeadBolts.Reset();
	ChosenPoints.Reset();
	LeadCount = INDEX_NONE;
	LeadRackCount = INDEX_NONE;
	ThrowsChosen = 0;
	bLanceStands = false;
	bRecalling = false;
	if (ACataclysmRecallMarker* Marker = DrawnLance.Get())
	{
		Marker->Destroy();
	}
	DrawnLance.Reset();

	// AND ERUPTIONS STILL TO STRIKE (DEM-FST-S-5): a use cut short erupts no more.
	StopTheEruptions();

	// AND THE DEATHS A RACK WITH A KILL CAP HEARD (DTH-XB-U-1): a kill after the use has ended adds nothing. The bolts
	// still in the air fly on, as every rack's always have.
	bWaitingForItsBolts = false;
	if (RackDeathHandle.IsValid())
	{
		if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
		{
			Events->OnDeath.Remove(RackDeathHandle);
		}
		RackDeathHandle.Reset();
	}

	// AND A HELD RACK'S COOLDOWN STARTS NOW, at its end, however it ended (DEM-AXE-U-5). Before the base ends the use,
	// while its actor info is still its own.
	// NOT WHEN REAP AGAIN PAID FOR IT, as `UCataclysmMovementSkill::EndAbility` has it: that spend clears the cooldown the use
	// started, and this one had not started when it was made.
	bHeldRackThisUse = false;
	bGathering = false;
	ThrowsGathered = 0;
	if (bCooldownWaitsForTheEnd)
	{
		bCooldownWaitsForTheEnd = false;
		if (ReapAgainSpentThisUse <= 0.0f)
		{
			bStartingTheCooldownAtTheEnd = true;
			ApplyCooldown(Handle, ActorInfo, ActivationInfo);
			bStartingTheCooldownAtTheEnd = false;
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility,
					  bWasCancelled);
}

bool UCataclysmProjectileSkill::RadiusIsAnAreaWithoutItsTag() const
{
	// WHERE THE SHAPE'S FIGURE TAKES THE LOB (`UCataclysmShapeParamRows::ParamsFor`): a shot that flies and is no trap.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && !Params.bPlacesTrap && Params.SpeedCmPerSecond > 0.0f
		&& Mine->StatForSkill(FName(UCataclysmShapeParamRows::ProjectileLobbedRadiusMetresStat), SkillTags, 0.0f) > 0.0f;
}

bool UCataclysmProjectileSkill::CanBeInterruptedByAHit() const
{
	// NOR WHILE ITS LANCE STANDS (DTH-SPR-S-1, 2026-12-14): the throw is over, and a hit has nothing to take from it.
	// NOR AN AXIS (2026-12-23).
	if (bLanceStands || bSpearStands)
	{
		return false;
	}

	// ONE SHOT, ALREADY IN THE AIR. See the header. `InFlight` is set only by a
	// skill that throws once, and is cleared when that shot finishes; a rack
	// never sets it, so a rack answers as every running skill does.
	//
	// SEVERAL SHOTS OF ONE USE ANSWER AS ONE DOES. Ruled 2026-10-12: `InFlight` is null only when the last of them
	// has finished. See `OnProjectileFinished`. NONE OF THIS IS THE BASIC ATTACK'S, whose use is over once its shots have
	// left and which names none of them here.
	if (InFlight)
	{
		return false;
	}

	// NOR WHILE ITS IMPACT ERUPTS (DEM-FST-S-5): the shot has landed and the eruptions are already set.
	if (EruptionsPending > 0)
	{
		return false;
	}

	return Super::CanBeInterruptedByAHit();
}

int32 UCataclysmProjectileSkill::BuryInStruck(const TArray<AActor*>& Struck)
{
	if (Struck.IsEmpty() || Params.OnDeathRangeCm <= 0.0f
		|| !UCataclysmShapeParamRows::ListHolds(Params.OnDeath, TEXT("Leap")))
	{
		return 0;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	int32 Buried = 0;
	for (AActor* Target : Struck)
	{
		// THE SKILL'S OWN DAMAGE AND ITS OWN TAGS GO WITH IT, because the axe
		// keeps striking long after the skill that threw it has ended. Reading
		// either off the character at the moment it leaps would credit the blow
		// to whatever the player used last.
		// AND WHO THE USE WAS CAST BY, so a skill gadget's axe leaping long after is still the gadget's while the
		// gadget stands. Ruled 2026-10-16, stack 2 (P5). THE WEAK POINTER ITSELF, NOT `Get`: a shot is buried when it
		// finishes, after a skill trap that cast it is used up, and only the identity still names that trap (ruled
		// 2026-10-21, #2462).
		// AND THE SKILL'S ROW, read now, while the skill is there, for every later leap. Issue #2764, slice 2a.
		UCataclysmBuriedWeapon* Left = UCataclysmBuriedWeapon::BuryIn(Target, Self, Params.OnDeathRangeCm,
																	  GetDamagePercent(), SkillTags,
																	  Params.bBurns, FreeRepeatCastBy,
																	  UCataclysmSkillLevels::RowThatLevels(this));
		if (!Left)
		{
			continue;
		}
		++Buried;

		// AND THE SKILL'S NAME, FOR THE LINES EACH LEAP WRITES, AND THE WEAPON DRAWN IN WHAT IT STRUCK, its blade
		// toward the creature from where the use was cast. Issue #2872: "nothing shows the axe leaping".
		Left->SkillName = SkillName;
		// AND WHAT EACH HOST IT LEAVES DEAD PAYS, AND THE AILMENT EACH NEW HOST IS GIVEN, from this row. Issue #2885, the
		// Death draft's N6, slice DS3: Hungering Soul's `KillFervour=2` and `Ailment=Necrosis`. Nought and empty for
		// every row that states neither, Harrower's among them, as `BuryIn` left them.
		Left->KillFervour = Params.KillFervour;
		Left->StatedAilment = Params.Ailment;
		// AND THE SPLIT THE USER'S ROWS GIVE IT, read now, with this skill's tags, and carried through every leap (ruled
		// 2026-12-10 for the Harrower, DEM-AXE-S-1, and Hungering Soul, DTH-WND-H-1; S5).
		Left->SplitHosts = SplitHostsWithRows();
		Left->SplitLessPercent = SplitLessPercentWithRows();
		Left->MostAtOnce = MostBuriedAtOnceWithRows();
		// AND WHETHER IT RETURNS TO THE THROWER WHEN ITS HOST DIES WITH NOBODY IN REACH (DTH-WND-H-4, 2026-12-14).
		Left->bReturnsWhenNothingInReach = SoulReturnsWithRows();
		// A THROW ALWAYS LODGES, AND PAST THE LIMIT THIS THROWER'S OLDEST WEAPON OF THIS SKILL IS TAKEN OUT, with no leap
		// and no blow. Hungering Soul's "up to 4 souls at once", read literally (ruled by the coordinating session
		// 2026-12-10). The one just lodged is the newest, so it is never the one taken out. Nothing with no limit.
		UCataclysmBuriedWeapon::KeepAtMost(GetWorld(), Self, Left->SkillRow, Left->MostAtOnce);
		Left->DrawIn(CastOrigin());
		UE_LOG(LogCataclysm, Display,
			TEXT("%s%s's weapon is buried in %s; when that one dies it leaps to the nearest living enemy within %.1f m%s."),
			UCataclysmBuriedWeapon::LogPrefix, *SkillName, *GetNameSafe(Target), Params.OnDeathRangeCm / 100.0f,
			Left->DrawnWeapon ? TEXT(", drawn in it") : TEXT(" (no mesh loaded, so nothing is drawn)"));
	}

	return Buried;
}

void UCataclysmProjectileSkill::LeaveGroundForFlight(const TArray<FVector>& Path, const FVector& To)
{
	// A THROWN WEAPON THAT EMBEDS LEAVES ITS GROUND ROUND ITSELF, where it landed, and not along its flight: the War
	// Greatsword's Sundering Throw (issue #2972), whose embedded sword is what is walked over. See `EmbedTheWeaponAt`.
	if (Params.bDisarmsUntilRecalled)
	{
		EmbedTheWeaponAt(To);
		return;
	}

	// A ROW THAT ERUPTS THE IMPACT AGAIN LEAVES NO PYRE AND NO ROW'S ZONE: the impact point erupts instead (Blood Pyre's
	// skill enchantment, DEM-FST-S-5, 2026-12-19). With no pyre there is no `OwnGroundRegenPercent` heal (ruled).
	if (EruptsAgainPercentWithRows() > 0.0f)
	{
		BeginTheEruptions(To);
		return;
	}

	if (!Params.LeavesGround())
	{
		// AND THE ZONE A ROW GIVES A PROJECTILE THAT STATES NO GROUND, where its flight ended: "at the impact
		// point". Ruled 2026-10-06. A point and never the path, whatever the projectile pierces: the row's
		// sentence names a point. Nothing for a character with no row.
		const int32 Before = Path.FindLastByPredicate([&To](const FVector& One) { return FVector::Dist2D(One, To) > 10.0; });
		LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, To, /*AtLeastCm=*/0.0f,
					   Before == INDEX_NONE ? FVector::ZeroVector : To - Path[Before]);
		return;
	}

	// PIERCE TELLS THE TWO KINDS APART. One that pierces travelled a line and
	// its text says the line burns: Emberhurl leaves "its flight path burning",
	// and Chain of Coals and Hellbrand are written the same way. One that does
	// not pierce stopped somewhere, and Blood Pyre's pyre and Magma Quake's
	// crater belong at that point and nowhere else.
	//
	// THE PIERCE A ROW GIVES COUNTS HERE TOO. Ruled 2026-10-07: a spell made to pierce by
	// `projectile_pierce_all` travelled a line, so ground it states is left along that line.
	if (PierceWithRows() > 0)
	{
		LeaveGroundAlongPath(Path);
	}
	else
	{
		ACataclysmGroundZone* Patch = LeaveGroundAt(To);

		// AND A ROW SENDS IT FORWARD, AWAY FROM THE USER, over its life (WAR-XB-P-4, 2026-12-19). See
		// `GroundSweepsForwardMetresStat`.
		const float SweepCm = GroundSweepsForwardCm();
		const AActor* Self = Avatar();
		if (Patch && Self && SweepCm > 0.0f && Patch->GetLifeSpan() > 0.0f)
		{
			FVector Away(To.X - Self->GetActorLocation().X, To.Y - Self->GetActorLocation().Y, 0.0f);
			if (!Away.Normalize())
			{
				Away = FVector(Self->GetActorForwardVector().X, Self->GetActorForwardVector().Y, 0.0f).GetSafeNormal();
			}
			GroundSweepCmPerSecond = SweepCm / Patch->GetLifeSpan();
			Patch->TravelAt(Away * GroundSweepCmPerSecond);
			GroundSweptThisUse = Patch;
		}
	}
}

const TCHAR* UCataclysmProjectileSkill::GroundSweepsForwardMetresStat = TEXT("ground_sweeps_forward_metres");

float UCataclysmProjectileSkill::GroundSweepsForwardCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Suppressing Fire's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(GroundSweepsForwardMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

ACataclysmPlantedWeapon* UCataclysmProjectileSkill::EmbedTheWeaponAt(const FVector& Where)
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}

	// THE GROUND ROUND THE SWORD FIRST, whatever happens to the sword: "Enemies that walk over the embedded sword take
	// bleed damage." `LeaveGroundAt` lays nothing for a row stating no ground, and its zone lays the row's
	// `GroundAilment` (`LeaveZoneAlong`).
	LeaveGroundAt(Where);

	// A ROW THAT LEAVES THE CHARACTER ARMED PLANTS NOTHING: Sundering Throw's skill enchantment (WAR-GS-S-3, ruled by the
	// coordinating session 2026-12-14), "no longer disarms you; the sword is back in your hand at once and its ground
	// lasts 3 seconds". The ground above is laid as ever (its 3 seconds are a second row, `persistent_area_duration`), and
	// with no sword in the ground nothing refuses the weapon's other skills (`ACataclysmPlantedWeapon::HeldBy`).
	if (ThrowDoesNotDisarmWithRows())
	{
		return nullptr;
	}

	// A FREE COPY THROWS NO WEAPON THE CHARACTER HOLDS. Wild magic, a gadget and a trap already refuse to cast a row
	// that disarms (`UCataclysmDungeonModifierEffects::WildMagicLeavesOut`); this covers any other free start.
	if (bFreeRepeat)
	{
		return nullptr;
	}

	// NO TIME TO COME BACK AFTER IS NO PLANT, for the reason `UCataclysmStrikeSkill::PlantTheWeapon` refuses one with no
	// window: it would be fighting unarmed for ever. The generator refuses such a row; reaching here means the imported
	// table is older than the sheet.
	if (Params.GroundDuration <= 0.0f)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' embeds its weapon and states no GroundDuration, so it would never come back. Nothing was "
				 "planted. Run tools/generate_datatable_assets.py."),
			*SkillName);
		return nullptr;
	}

	// ONE WEAPON IN THE GROUND AT A TIME. `Plant` refuses a second and says so; asked here too so nothing is logged
	// as a plant that did not happen.
	if (ACataclysmPlantedWeapon::HeldBy(Self))
	{
		return nullptr;
	}

	// WHAT IS IN THE GROUND, ASKED OF THE CHARACTER, as `UCataclysmStrikeSkill::PlantTheWeapon` asks it. A test caster
	// has no weapon slots component and answers empty, which nothing turns on.
	FString WeaponType;
	if (const UCataclysmWeaponSlotsComponent* Slots = Self->FindComponentByClass<UCataclysmWeaponSlotsComponent>())
	{
		WeaponType = Slots->GetEquippedWeaponType();
	}

	// NO FIRE TO GROW HOTTER AND NO RATE TO GROW IT BY: those are Buried Fire's. The ground above burns, or bleeds, by
	// itself.
	ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::Plant(Self, Where, WeaponType, /*InFire=*/nullptr,
																	/*InMorePerSecond=*/0.0f);
	if (!Sword)
	{
		return nullptr;
	}

	// AND IT COMES BACK BY ITSELF, the plan's reading 10 ("It returns by itself at 5 s"). `GroundDuration` is the row's
	// only five: how long the ground round the sword lasts and how long the sword stands, as Buried Fire's ten is both.
	Sword->ReturnAfter(Params.GroundDuration);

	// IT IS SEEN STANDING THERE, slanting the way it flew. A picture and nothing else.
	float FloorZ = static_cast<float>(Where.Z);
	CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Where, FloorZ);
	const FVector Foot(Where.X, Where.Y, FloorZ);
	UCataclysmMinionBodyComponent::GiveTo(*Sword, SkillRow, FCataclysmMinionBodies::StandingSword, Foot,
										  static_cast<float>((Where - Self->GetActorLocation()).Rotation().Yaw), /*InsteadOf=*/nullptr);

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' embedded its weapon at %s; it comes back by itself in %.1f seconds."),
		   *SkillName, *Where.ToCompactString(), Params.GroundDuration);
	return Sword;
}

FVector UCataclysmProjectileSkill::PullTowardAimPoint() const
{
	return ScaledProjectileSpeed() <= 0.0f ? Destination : Super::PullTowardAimPoint();
}

void UCataclysmProjectileSkill::DrawTheLanding() const
{
	DrawTheLandingAt(Destination, FVector::ForwardVector);
}

void UCataclysmProjectileSkill::DrawTheLandingAt(const FVector& Where, const FVector& Toward) const
{
	const AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}
	// ITS OWN LOOK IN PLACE OF THE BURST every skill draws.
	if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Arrive))
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, Where, Where + Toward);
		return;
	}
	UCataclysmStrikeEffect::PlayAt(Self, Where, Toward, UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()),
								   ScaledRadiusCm());
}

const TCHAR* UCataclysmProjectileSkill::ProjectileArcsOnToStat = TEXT("projectile_arcs_on_to");
const TCHAR* UCataclysmProjectileSkill::ProjectileArcsOnMetresStat = TEXT("projectile_arcs_on_metres");

int32 UCataclysmProjectileSkill::ArcsOnToWithRows() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0, FMath::RoundToInt(Mine->StatForSkill(FName(ProjectileArcsOnToStat), SkillTags, 0.0f)))
		: 0;
}

float UCataclysmProjectileSkill::ArcsOnCmWithRows() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ProjectileArcsOnMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

bool UCataclysmProjectileSkill::ArcsOn() const
{
	return ArcsOnToWithRows() > 0 && ArcsOnCmWithRows() > 0.0f
		&& !UCataclysmAbilitySystemComponent::StrikesOneEnemyAtATime(Avatar(), SkillTags);
}

TArray<AActor*> UCataclysmProjectileSkill::EnemiesItArcsOnTo(const TArray<AActor*>& Struck) const
{
	TArray<AActor*> ArcedTo;
	AActor* Self = Avatar();
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Self || !Mine || Struck.IsEmpty() || !ArcsOn())
	{
		return ArcedTo;
	}
	const float ReachCm = ArcsOnCmWithRows();
	const AActor* From = Struck[0];
	for (int32 Left = ArcsOnToWithRows(); Left > 0; --Left)
	{
		// THE NEAREST FIRST, as the search lists them, and not one another cast of a gadget's volley has struck.
		AActor* Next = nullptr;
		for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, From->GetActorLocation(), ReachCm))
		{
			if (!Struck.Contains(Near) && !ArcedTo.Contains(Near) && Mine->MayStrikeInItsVolley(UseNumber, Near))
			{
				Next = Near;
				break;
			}
		}
		if (!Next)
		{
			break;
		}
		DrawTheLandingAt(Next->GetActorLocation(), Next->GetActorLocation() - From->GetActorLocation());
		DrawFireLeaping(From->GetActorLocation(), *Next);
		ArcedTo.Add(Next);
		From = Next;
	}
	return ArcedTo;
}

int32 UCataclysmProjectileSkill::Land()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return 0;
	}

	// PIERCE IS WHAT TELLS THE TWO KINDS APART. One that pierces is a line and
	// hits what it passes; one that does not lands and hits in a radius. See the
	// class comment.
	TArray<AActor*> Targets;
	//
	// THE PIERCE A ROW GIVES COUNTS AS THE SKILL'S OWN. Ruled 2026-10-07: "Spells pierce through all enemies in
	// their path" makes a spell's beam hit along its line and not in a radius where it was aimed.
	const int32 Pierces = PierceWithRows();

	// WHOEVER A ROW DRAGS TO THE POINT FIRST (Crush, 2026-12-23): see `ProjectileDragsFirstWithinMetresStat`. FOR A BEAM TOO,
	// whose line ends at the point. AND WHERE HEAVIEST BODY TAKES THEM TO THE STRONGEST ENEMY INSTEAD, IT STRIKES THERE: "an
	// area skill that pulls before it strikes then strikes there" (the Singularity's tree). Asked before anybody is moved.
	if (const float DragsFirstCm = AreaFromWornRowsCm(ProjectileDragsFirstWithinMetresStat); DragsFirstCm > 0.0f)
	{
		const AActor* const Heaviest = UCataclysmEnemyMoves::HeaviestNear(Self, Destination);
		const FVector There = Heaviest ? Heaviest->GetActorLocation() : Destination;
		const TArray<AActor*> Dragged = DragToward(Destination, DragsFirstCm, /*MostCm=*/0.0f, /*bBeforeTheStrike=*/true,
												   [](const AActor*) { return false; });
		if (Heaviest && Dragged.ContainsByPredicate([Heaviest](const AActor* Each) { return Each != Heaviest; }))
		{
			Destination = There;
		}
	}

	if (Pierces > 0)
	{
		// Pierce is how many it passes THROUGH, so it hits one more than that.
		Targets = UCataclysmTargeting::FindEnemiesInLine(
			GetWorld(), Self, Origin, Destination, ScaledRadiusCm(),
			Pierces + 1);
	}
	else
	{
		const auto InReach = [this, Self]
		{
			return UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Destination, ScaledRadiusCm(),
															Params.MaxTargets);
		};
		// WHOEVER COLLAPSING STAR OR BLACK STAR PULLS FIRST, and the landing is where they are pulled to.
		Destination = GatherBeforeTheStrike(Destination);
		Targets = InReach();
		// HEAVIEST BODY: one that pulls before it strikes pulls to the strongest first and then strikes there.
		if (!bPulledAtDelayStart && PullsBeforeItStrikes())
		{
			bPulledFirst = false;
			// BUT NOT ONE THAT A ROW MAKES PULL TO ITS USER (Snatch, 2026-12-23): it does not pull to where it strikes, and each
			// pull asks for the strongest enemy near the user by itself.
			const TOptional<FVector> There = FromWornRows(PullsToItsUserStat) > 0.0f
				? TOptional<FVector>()
				: PullToTheStrongestFirst(Destination, Targets);
			if (There)
			{
				Destination = There.GetValue();
				Targets = InReach();
			}
		}
		// AND THE AREA IS SEEN, whether or not anybody stood in it.
		DrawTheLanding();
	}
	// AND THE LINE A LANCE GOES, which has no flight of its own to show, for a skill that has a look for it (Compel). AND THE LINE TO THE
	// CREATURE IT IS CAST THROUGH.
	if (ScaledProjectileSpeed() <= 0.0f)
	{
		if (const AActor* const Through = StartsFrom.Body.Get(); Through && Through != Self)
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Step, Self->GetActorLocation(), Through->GetActorLocation(), Through);
		}
		DrawItsOwnEffects(ECataclysmVisualMoment::Way, Origin, Destination);
	}
	// AND EVERYBODY IN THE USER'S GRAVITY WELL WHEN IT LANDS IN ONE (Crush, 2026-12-23), one that pierces included, by the
	// well's own shape, which is a line for a user whose spells pierce.
	if (FromWornRows(StrikesAllInOwnPullingGroundStat) > 0.0f)
	{
		for (TActorIterator<ACataclysmGroundZone> Zone(GetWorld()); Zone; ++Zone)
		{
			if (Zone->GetOwner() == Self && !Zone->IsActorBeingDestroyed()
				&& Zone->SkillRowItWasLeftWith == GravityWellRow && Zone->Covers(Destination))
			{
				for (AActor* InIt : Zone->EnemiesInside(*Self))
				{
					Targets.AddUnique(InIt);
				}
			}
		}
	}
	// AND THOSE IT ARCS ON TO, WHEN A ROW SAYS SO (Compel's skill enchantment, DEM-STF-H-2, 2026-12-21), struck with them.
	Targets.Append(EnemiesItArcsOnTo(Targets));

	// THE ENEMY NEAREST THE USER FIRST, WHERE A ROW MAKES IT PULL TO ITS USER (Snatch, 2026-12-23), so none is stopped by the
	// body of one that has yet to come the same way: they were listed from where it landed.
	if (Params.bPullsToLandingPoint && FromWornRows(PullsToItsUserStat) > 0.0f)
	{
		const FVector Feet = CastOrigin();
		Targets.Sort([&Feet](const AActor& A, const AActor& B)
		{
			return FVector::DistSquared2D(A.GetActorLocation(), Feet) < FVector::DistSquared2D(B.GetActorLocation(), Feet);
		});
	}

	// AND THE USER ITSELF, WHEN ITS DEPLOYABLE CAST THIS AND IT STANDS INSIDE THE RADIUS IT LANDS IN. Ruled 2026-10-19
	// (B2, B5), for "Your deployables and traps deal full damage to you if you are within their blast radius". NOT A
	// BEAM THAT PIERCES, whose line is a path and not a blast, and NOT A LANDING LIMITED TO ONE TARGET, which is a
	// single-target blow: both judgements of the writing session. In the same attack as the enemies, after them, as
	// `UCataclysmStrikeSkill::SwingOnce` strikes it. AND A SKILL TRAP ALREADY USED UP IS FOUND BY THE USE'S IDENTITY OF
	// IT (traps layer 7, K1, ruled 2026-10-22), for a landing a row's cast delay holds back until the trap is gone.
	AActor* const StruckWearer = Pierces > 0 || Params.MaxTargets == 1
		? nullptr
		: UCataclysmDeployableSelfBlast::WearerInSphere(
			GetWorld(), Self, FreeRepeatCastBy.Get(), Destination, ScaledRadiusCm(), FreeRepeatCastBy);
	const bool bBeganForTheUser = StruckWearer && BeginAttackOn(Targets);
	{
		// NOT FOR A BEAM, whose line is a path and not an area.
		FCataclysmAreaStrike LandingHere(*this, Pierces > 0 ? TOptional<FCataclysmStruckArea>()
															: AreaFor(Destination, ScaledRadiusCm(), Params.MaxTargets),
										 -1.0f, Params.MaxTargets);
		HitTargets(Targets);
	}

	// AND THE EFFECTS THE ROW NAMES, ON EVERY TARGET THE BLOW LANDED ON, as a Strike lays them once its blows are
	// dealt. Ruled by the coordinating session 2026-11-17 (issue #2580): a projectile delivers what any hit does, and
	// until then neither a beam's landing nor a flying shot's contact laid a named effect. No projectile row states
	// one today, so no row changes for this.
	TArray<AActor*> Landed;
	for (AActor* Target : Targets)
	{
		if (BlowLandedOn(Target))
		{
			ApplyNamedEffectsTo(Target);
			Landed.Add(Target);
		}
	}
	DrawOnTheStruck(Landed, Destination);
	if (StruckWearer)
	{
		StrikeTheWearerInItsDeployablesBlast(StruckWearer, GetDamagePercent());
	}
	if (bBeganForTheUser)
	{
		EndAttack();
	}

	// AND THE CASTER'S OWN MINIONS IN THE BEAM'S AREA EXPLODE, IF THE ROW SAYS SO: its line when it pierces, the
	// circle it lands in when it does not, the two searches above. Issue #2885, the Death draft's N3. A shot with a
	// speed detonates when it finishes, along the line it flew (`OnProjectileFinished`). ASKED OF EVERY SHOT since the
	// finishing of the Death Cataclysm (2026-11-26); `DetonateOwnMinionsWhere` asks the key, or Lit Fuse.
	if (Pierces > 0)
	{
		DetonateOwnMinionsAlong(Origin, Destination, ScaledRadiusCm());
	}
	else
	{
		DetonateOwnMinionsAround(Destination, ScaledRadiusCm());
	}

	// AND EVERYTHING THE CASTER COMMANDS STRIKES THE SAME ENEMY, IF THE ROW SAYS
	// SO. The Staff's Compel: "everything you command strikes that same enemy at
	// once, wherever it happens to be standing." Its `CommandStrike=1` was parsed
	// and read by nothing until 2026-09-02. The order itself is
	// `UCataclysmSkillTemplate::OrderEveryCommandedStrikeOn` since 2026-11-24, so a
	// strike can give it too (issue #2885, the Greatsword's Gravebell).
	//
	// THE FIRST ENEMY THE LANCE HIT, AND ONLY THAT ONE: "that same enemy" is one, and the
	// search above lists the nearest to where it landed first.
	//
	// UNLESS A ROW MAKES THE LANCE ARC ON (DEM-STF-H-2, 2026-12-21): "your minions split
	// their strike between all of them", every enemy the lance struck.
	if (Params.bCommandStrike && !Targets.IsEmpty())
	{
		if (ArcsOn())
		{
			OrderEveryCommandedStrikeAmong(Targets);
		}
		else
		{
			OrderEveryCommandedStrikeOn(Targets[0]);
		}
	}

	// AND WHAT THREE ROWS OF THE VOID'S LEAVE AT WORK ROUND THE POINT (2026-12-23), each nothing with no row.
	HoldThemToThePoint(Targets);
	LeaveTheArmsSeizing(Targets);
	RollTheMoonOn(!Targets.IsEmpty());

	++Landings;
	return Targets.Num();
}

const TCHAR* UCataclysmProjectileSkill::LandingDragsBackSecondsStat = TEXT("landing_drags_back_seconds");
const TCHAR* UCataclysmProjectileSkill::LandingDragsBackBeyondMetresStat = TEXT("landing_drags_back_beyond_metres");

void UCataclysmProjectileSkill::HoldThemToThePoint(const TArray<AActor*>& Struck) const
{
	UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	const float Seconds = FromWornRows(LandingDragsBackSecondsStat);
	const float BeyondCm = FromWornRows(LandingDragsBackBeyondMetresStat) * 100.0f;
	if (!Mine || !World || Seconds <= 0.0f || BeyondCm <= 0.0f || Struck.IsEmpty())
	{
		return;
	}
	TArray<TWeakObjectPtr<AActor>> Watched;
	for (AActor* Each : Struck)
	{
		Watched.Add(Each);
	}
	// WHAT COMES "INTO" THIS ONE IS WHOEVER OF THEM GETS TOO FAR AWAY.
	const TSharedRef<FStandingArea> Tether = MakeShared<FStandingArea>();
	Tether->Caster = Avatar();
	Tether->EndsAtSeconds = World->GetTimeSeconds() + Seconds;
	Tether->Left = Watched.Num();
	Tether->WhoIsIn = [Watched, Point = Destination, BeyondCm](AActor&)
	{
		TArray<AActor*> Away;
		for (const TWeakObjectPtr<AActor>& Each : Watched)
		{
			if (Each.IsValid() && FVector::Dist2D(Each->GetActorLocation(), Point) > BeyondCm)
			{
				Away.Add(Each.Get());
			}
		}
		return Away;
	};
	Tether->Does = [Point = Destination](AActor& By, AActor& Each)
	{
		FCataclysmPullRules Rules;
		Rules.bOutsideTheHalving = true;
		UCataclysmSkillEffects::ApplyPullFrom(&By, &Each, Point, /*DistanceCm=*/0.0f, Rules);
	};
	for (AActor* Each : Tether->WhoIsIn(*Avatar()))
	{
		Tether->Inside.Add(Each);
	}
	FStandingArea::Stand(Tether, *Mine, *World);
}

const TCHAR* UCataclysmProjectileSkill::LandingSeizesTheNextSecondsStat = TEXT("landing_seizes_the_next_seconds");
const TCHAR* UCataclysmProjectileSkill::LandingSeizesTheNextWithinMetresStat = TEXT("landing_seizes_the_next_within_metres");

void UCataclysmProjectileSkill::LeaveTheArmsSeizing(const TArray<AActor*>& Struck) const
{
	UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	const float Seconds = FromWornRows(LandingSeizesTheNextSecondsStat);
	const float WithinCm = AreaFromWornRowsCm(LandingSeizesTheNextWithinMetresStat);
	if (!Mine || !World || !Avatar() || Seconds <= 0.0f || WithinCm <= 0.0f)
	{
		return;
	}
	const TSharedRef<FStandingArea> Arms = MakeShared<FStandingArea>();
	Arms->Caster = Avatar();
	Arms->EndsAtSeconds = World->GetTimeSeconds() + Seconds;
	Arms->Left = 1;
	Arms->WhoIsIn = [Point = Destination, WithinCm](AActor& By)
	{
		return UCataclysmTargeting::FindEnemiesInSphere(By.GetWorld(), &By, Point, WithinCm);
	};
	// "THE NEXT ENEMY ... AS WELL": not one that it has seized already.
	for (AActor* Each : Struck)
	{
		Arms->Done.Add(Each);
	}

	// ALL THAT THE SKILL DOES TO ONE, with the figures of this use: it is long over by then.
	const FCataclysmHitDelivery Delivery = LaterBlowOfThisUse(!Struck.IsEmpty());
	// TO ITS USER, WHERE A ROW SAYS SO, WHEREVER THEY STAND BY THEN; a cast from elsewhere to the place it came from, as the
	// skill's own drag goes (ruled by the coordinating session 2026-12-23).
	const TOptional<FVector> CameFrom = StartsElsewhere() ? TOptional<FVector>(CastOrigin()) : TOptional<FVector>();
	Arms->Shown = FCataclysmSkillVisuals::BeginStanding(*Avatar(), LooksAs(), TypeItsEffectsAreDrawnAs(),
														ECataclysmVisualMoment::HoldsAPlace, Destination, WithinCm);
	Arms->Does = [Row = LooksAs(), Type = TypeItsEffectsAreDrawnAs(), Point = Destination, bToItsUser = FromWornRows(PullsToItsUserStat) > 0.0f, CameFrom, Percent = GetDamagePercent(),
				  DragsCm = Params.ForcedMovementDistanceCm, HoldsSeconds = Params.ForcedMovementDuration,
				  bSplinters = Params.Ailment.Equals(TEXT("VoidSplinter")), Tags = SkillTags, Delivery,
				  Skill = TWeakObjectPtr<const UCataclysmProjectileSkill>(this)](AActor& By, AActor& Each)
	{
		const FVector Stood = Each.GetActorLocation();
		UCataclysmSkillEffects::ApplyPullFrom(&By, &Each, bToItsUser ? CameFrom.Get(By.GetActorLocation()) : Point, DragsCm,
											  FCataclysmPullRules());
		DrawTheWayItWasDragged(By, Row, Type, Stood, Each);
		UCataclysmSkillEffects::ApplyHit(&By, &Each, Percent, Tags, Delivery);
		if (UCataclysmSkillEffects::IsDead(&Each) || AtNoHealth(&Each))
		{
			return;
		}
		UCataclysmSkillEffects::ApplyPin(&By, &Each, HoldsSeconds);
		const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
		FCataclysmSkillVisuals::BeginWound(By, Each, Row, Type, Point, MakeArrayView(&Pin, 1), ECataclysmVisualMoment::Pinned);
		if (bSplinters)
		{
			SplinterBySkill(By, Each, Skill.Get(), Tags);
		}
	};
	FStandingArea::Stand(Arms, *Mine, *World);
}

const TCHAR* UCataclysmProjectileSkill::LandingRollsOnMetresStat = TEXT("landing_rolls_on_metres");
const TCHAR* UCataclysmProjectileSkill::LandingRollsOnPercentStat = TEXT("landing_rolls_on_percent");

void UCataclysmProjectileSkill::RollTheMoonOn(bool bStruckSomebody) const
{
	UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	const float RollsCm = FromWornRows(LandingRollsOnMetresStat) * 100.0f;
	const float Percent = FromWornRows(LandingRollsOnPercentStat);
	if (!Mine || !World || !Self || RollsCm <= 0.0f || Percent <= 0.0f)
	{
		return;
	}
	// "AWAY FROM YOU": from the player's own place, a trap's or a gadget's cast too. Landed on the player, the way they face.
	FVector Along = (Destination - Self->GetActorLocation()) * FVector(1.0, 1.0, 0.0);
	Along = Along.IsNearlyZero(1.0) ? Self->GetActorForwardVector().GetSafeNormal2D() : Along.GetSafeNormal();

	const FCataclysmHitDelivery Delivery = LaterBlowOfThisUse(bStruckSomebody);
	// AS WIDE AS IT IS SEEN, and wider with the user's area of effect.
	const float WideCm = MoonDrawnRadiusCm * AreaOfEffectMultiplier();

	/** The moon as it rolls. */
	struct FRolls
	{
		FVector At;
		float LeftCm;
		TSet<TWeakObjectPtr<AActor>> Struck;
	};
	const TSharedRef<FRolls> Moon = MakeShared<FRolls>(FRolls{Destination, RollsCm, {}});
	FCataclysmUntilOver::Ask(*Mine, *World, FStandingArea::AskedEverySeconds,
					 [Moon, Along, Percent, WideCm, Delivery, Tags = SkillTags, Caster = TWeakObjectPtr<AActor>(Self)]()
	{
		AActor* const By = Caster.Get();
		UWorld* const In = By ? By->GetWorld() : nullptr;
		if (!In || UCataclysmSkillEffects::IsDead(By) || Moon->LeftCm <= 0.0f)
		{
			return false;
		}
		const float StepCm = FMath::Min(Moon->LeftCm, MoonRollsCmPerSecond * FStandingArea::AskedEverySeconds);
		// A WALL STOPS IT. The trace passes through every body.
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(CataclysmMoonRolls), /*bInTraceComplex=*/false, By);
		const FVector Middle = Moon->At + FVector(0.0, 0.0, MoonDrawnRadiusCm * 0.5);
		FHitResult Wall;
		if (In->LineTraceSingleByChannel(Wall, Middle, Middle + Along * (StepCm + WideCm), ECC_Visibility, Sight))
		{
			return false;
		}
		Moon->At += Along * StepCm;
		Moon->LeftCm -= StepCm;
		TArray<AActor*> InItsWay = UCataclysmTargeting::FindEnemiesInSphere(In, By, Moon->At, WideCm);
		// THE FARTHEST AHEAD FIRST, so none is pushed against the back of one that has yet to go.
		InItsWay.Sort([&Along](const AActor& A, const AActor& B)
		{
			return FVector::DotProduct(A.GetActorLocation(), Along) > FVector::DotProduct(B.GetActorLocation(), Along);
		});
		for (AActor* Each : InItsWay)
		{
			if (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each))
			{
				continue;
			}
			if (!Moon->Struck.Contains(Each))
			{
				Moon->Struck.Add(Each);
				UCataclysmSkillEffects::ApplyHit(By, Each, Percent, Tags, Delivery);
				if (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each))
				{
					continue;
				}
			}
			// AS FAR AS THE MOON ROLLED, so it is kept ahead of it: a steady push, which no earlier one shortens.
			bool bStopped = false;
			if (UCataclysmSkillEffects::MoveSteadily(By, Each, Each->GetActorLocation() + Along * RollsAwayFromCm, StepCm,
													 /*bAway=*/false, bStopped))
			{
				UCataclysmSkillEffects::NoteSteadyMove(By, Each, /*bPush=*/true, bStopped);
			}
		}
		return Moon->LeftCm > 0.0f;
	});
}

const TCHAR* UCataclysmProjectileSkill::ProjectileOpensAnEyeSecondsStat = TEXT("projectile_opens_an_eye_seconds");
const TCHAR* UCataclysmProjectileSkill::EyeBoltWithinMetresStat = TEXT("eye_bolt_within_metres");
const TCHAR* UCataclysmProjectileSkill::EyeBoltPercentStat = TEXT("eye_bolt_percent");
const TCHAR* UCataclysmProjectileSkill::EyesAtOnceStat = TEXT("eyes_at_once");

void UCataclysmProjectileSkill::OpenAnEyeAt(const FVector& Where) const
{
	UCataclysmAbilitySystemComponent* Mine = Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	UWorld* World = GetWorld();
	const float Seconds = FromWornRows(ProjectileOpensAnEyeSecondsStat);
	const float WithinCm = FromWornRows(EyeBoltWithinMetresStat) * 100.0f;
	const float Percent = FromWornRows(EyeBoltPercentStat);
	const int32 Most = FMath::RoundToInt(FromWornRows(EyesAtOnceStat));
	if (!Mine || !World || Seconds <= 0.0f || WithinCm <= 0.0f || Percent <= 0.0f || Most <= 0)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	Mine->OpenEyes.RemoveAll([Now](const TSharedPtr<FCataclysmOpenEye>& Each)
	{
		return !Each.IsValid() || Each->ClosesAtSeconds < Now;
	});
	// ONE TOO MANY CLOSES THE OLDEST.
	while (Mine->OpenEyes.Num() >= Most)
	{
		Mine->OpenEyes.RemoveAt(0);
	}
	const TSharedPtr<FCataclysmOpenEye> Eye = MakeShared<FCataclysmOpenEye>();
	Eye->At = Where;
	Eye->ClosesAtSeconds = Now + Seconds;
	Mine->OpenEyes.Add(Eye);

	constexpr float LooksEverySeconds = 1.0f;
	FCataclysmUntilOver::Ask(*Mine, *World, LooksEverySeconds,
					 [Eye, WithinCm, Percent, Speed = ScaledProjectileSpeed(), Crit = CritChancePercent, Tags = SkillTags,
					  Cast = FreeRepeatCastBy, Owner = TWeakObjectPtr<UCataclysmAbilitySystemComponent>(Mine),
					  Skill = TWeakObjectPtr<const UCataclysmProjectileSkill>(this)]()
	{
		UCataclysmAbilitySystemComponent* const Theirs = Owner.Get();
		AActor* const By = Theirs ? Theirs->GetAvatarActor() : nullptr;
		UWorld* const In = By ? By->GetWorld() : nullptr;
		if (!In || UCataclysmSkillEffects::IsDead(By) || !Theirs->OpenEyes.Contains(Eye))
		{
			if (Theirs)
			{
				Theirs->OpenEyes.Remove(Eye);
			}
			return false;
		}
		// THE NEAREST IT CAN SEE. The trace passes through every body.
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(CataclysmEyeSees), /*bInTraceComplex=*/false, By);
		for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(In, By, Eye->At, WithinCm))
		{
			FHitResult Wall;
			const FVector Way = Each->GetActorLocation() - Eye->At;
			if (UCataclysmSkillEffects::IsDead(Each) || UCataclysmSkillEffects::IsUntargetable(Each)
				|| In->LineTraceSingleByChannel(Wall, Eye->At, Each->GetActorLocation(), ECC_Visibility, Sight))
			{
				continue;
			}
			// ONE THAT STANDS IN THE EYE IS SHOT AT THE WAY THE PLAYER LOOKS: a shot needs somewhere to fly.
			const FVector Toward = Way.IsNearlyZero(1.0) ? By->GetActorForwardVector() : Way.GetSafeNormal();
			// A BOLT OF THE SKILL'S OWN, so it lays the skill's splinter, at the row's percent.
			if (ACataclysmProjectile* Bolt = ACataclysmProjectile::Fire(
					By, Eye->At, Eye->At + Toward * (Way.Size() + EyeBoltFliesPastCm), ACataclysmProjectile::DefaultBodyRadiusCm,
					Speed, /*InPierce=*/0, /*bInReturns=*/false, Percent, Tags, /*bInBurns=*/false, /*InBodyMesh=*/nullptr,
					/*InFlightSeconds=*/0.0f, Crit, /*InSkillHealthCostPercent=*/-1.0f, Skill.Get()))
			{
				Bolt->StrikeOnly(Each);
				Bolt->bDetonatesWhenItStops = false;
				Bolt->bStrikesFromAPoint = true;
				Bolt->StrikesFromPoint = Eye->At;
				Bolt->CastBy = Cast;
				++Eye->Bolts;
			}
			break;
		}
		// THE LAST BOLT IS LOOSED AS IT CLOSES.
		if (In->GetTimeSeconds() > Eye->ClosesAtSeconds - LooksEverySeconds * 0.5)
		{
			Theirs->OpenEyes.Remove(Eye);
			return false;
		}
		return true;
	});
}

void UCataclysmProjectileSkill::LandThenFinish()
{
	Land();
	LeaveGroundForFlight({Origin, Destination}, Destination);

	// AND THE USE STAYS OPEN WHILE THE SPEAR STANDS, WHEN A ROW LETS IT BE PULLED BACK (Axis, 2026-12-23).
	if (KeepsTheSpearStanding())
	{
		return;
	}

	// Emberhurl hits "once going out and once returning to your hand". A beam
	// that returns has no flight time either way, so the second hit is
	// immediate. A real projectile turns round by itself and never reaches here.
	if (Params.bReturns && Landings < 2)
	{
		Return();
		return;
	}

	// AND STAYS OPEN FOR ITS ERUPTIONS, as a flying shot's use does (DEM-FST-S-5).
	if (EruptionsPending > 0 && IsActive())
	{
		bWaitingForEruptions = true;
		return;
	}

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

void UCataclysmProjectileSkill::Return()
{
	// The same line walked backwards, so the same enemies are struck a second
	// time, which is what "hitting each enemy twice" means.
	Swap(Origin, Destination);
	Land();
	Swap(Origin, Destination);

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

// ==========================================================================
// SelfBuff -- Burning Wrath, Martyr's Ember
// ==========================================================================

void UCataclysmSelfBuffSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// WHETHER THIS USE LASTS UNTIL ITS CASTER MOVES (Fortify's skill enchantment, WAR-2HXB-P-4, 2026-12-19). Its
	// cooldown is put off by `ApplyCooldown` during the commit, so every way the use ends after it starts the cooldown,
	// Touch of Nothing's refusal included ("a negated self-buff cast still spends its mana and its cooldown").
	bCooldownWaitsForTheEnd = false;
	if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}
	bLastsUntilMovedThisUse = !bFreeRepeat && LastsUntilYouMove();

	// A ROW MAY HOLD THE BUFF AS AN AURA, WITH NO DURATION (Burning Wrath's skill enchantment, DEM-GAX-P-5, 2026-12-19).
	// See `BuffHeldAsAuraStat`. Asked once, here, for the whole of this activation.
	const bool bHoldsAsAura = HeldAsAuraWithRows(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
	bHeldAsAura = false;
	AActor* Self = Avatar();
	if (!Self || (Params.Duration <= 0.0f && !bHoldsAsAura))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// TOUCH OF NOTHING REFUSES THE BUFF, AFTER THE CAST IS PAID FOR. Issue #1722: the project owner ruled that a
	// negated self-buff cast still spends its mana and its cooldown, which `CommitAndBegin` above has done.
	if (UCataclysmStacks::NegatesTheNextBuff(
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self))))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// AND A ROW MAY LEAP THE CASTER FIRST, BEFORE ANYTHING BELOW IS COUNTED OR GRANTED: "Unbroken leaps you to a point
	// within 8 meters and plants you there" (DEM-GS-P-6, 2026-12-14). Before the tallies are reset and the buff granted,
	// so a stand-still buff's first second is counted from where it lands. A negated cast, refused above, leaps nobody,
	// as a negated Smoke Bomb blinks nobody. See `BuffLeapsMetresStat`.
	LeaptFromThisCast = Self->GetActorLocation();
	const float LeapCm = bFreeRepeatHasOrigin ? 0.0f : LeapsCmWithRows();
	if (LeapCm > 0.0f)
	{
		BlinkTheCasterTo(ThrownLandingWithin(LeapCm));
		UE_LOG(LogCataclysm, Log, TEXT("'%s' leapt its caster %.0fcm."), *SkillName,
			   FVector::Dist2D(LeaptFromThisCast, Self->GetActorLocation()));
	}
	LeaptToThisCast = Self->GetActorLocation();
	StoodWhenItWentUp = LeaptToThisCast;
	if (LeapCm > 0.0f && DrawsItsOwnEffects())
	{
		// SEEN AS A WAY THROUGH THE AIR AND A STAMP WHERE IT COMES DOWN (2026-12-23).
		DrawItsOwnEffects(ECataclysmVisualMoment::Step, LeaptFromThisCast, LeaptToThisCast, Self);
		if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Ground))
		{
			DrawTheStrikeAt(LeaptToThisCast, StampsRadiusCm);
		}
	}

	// Burning Wrath is "4% more damage for every enemy currently
	// burning within 15 meters", so the count is taken once, when it goes up,
	// not continuously. An enemy that dies or stops burning during the ten
	// seconds does not lower it, and one that catches fire does not raise it.
	// RESET ON EVERY CAST. An ability is instanced per actor, so one instance
	// stands for one character's Butcher's Heat across every use of it: a tally
	// left from the last use would start the next one already hot.
	KillsCounted = 0;
	// AND THIS USE'S CUTS AND CAUGHT SHOTS START AFRESH (DEM-AXE-P-6 and DEM-WHP-P-6, 2026-12-18).
	ClearCuts();
	CutsTaken = 0;
	ShotsCaught = 0;
	// AND THE HITS ON BURNING ENEMIES IT HAS COUNTED, AND THE FIRES THEY CONSUMED (DEM-SW-P-1, 2026-12-21).
	BurningHitsCounted = 0;
	FiresConsumedByHits = 0;
	LastConsumedFireLit = 0;
	// AND THE HITS IT HAS CHAINED (WAR-FST-U-1).
	HitsChained = 0;
	LastChainedAmount = 0.0f;
	LastChainedOnto.Reset();
	ShotsThrownBack.Reset();
	// AND THE SHOTS IT HAS SWALLOWED (VOI-GS-P-2, 2026-12-23).
	ShotsSwallowed = 0;
	LastSwallowedAt = -1.0;
	// LENGTHENED BY `skill_duration` AND `buff_duration`, in one bucket. Issue
	// #1833: "Buff effects you apply last 30%-60% longer" and "Your support
	// ability duration is increased by 50%-100%", ruled 2026-09-30. The same
	// figure is the buff's tag, its timer and its total below, so the three
	// cannot disagree.
	const float Lasts = Params.Duration * OwnDurationMultiplier(/*bIsBuff=*/true);
	TotalDuration = Lasts;
	// AND KEPT FOR A KILL THAT PUTS THE TIME BACK TO ITS WHOLE (Battle Rage, issue #2972), the lengthened figure, so the
	// refill is to what this cast was given and not to the row's bare seconds.
	LastsThisCast = Lasts;
	KillRefreshes = 0;
	// AND A PRESS OF THIS USE'S OWN KEY IS NOT YET A SECOND PRESS (WAR-AXE-P-6). See `InputPressed`.
	bKeyReleasedThisUse = false;
	PressAgainStruck.Reset();
	PressAgainBlowPercent = 0.0f;

	// RESET ON EVERY CAST, for the reason the kill tally above is: an ability is
	// instanced per actor, so one instance stands for this character's Held Fast
	// across every use of it, and a count left from the last use would start the
	// next one part way through.
	Repeats = 0;
	LastRepeatLit = 0;
	LastRepeatShoved = 0;
	TerrainLeft = 0;
	CooldownsReturned = 0;
	AttackersLit = 0;
	SecondsHeld = 0;
	BlowsLaidOn = 0;
	ThrowsMade = 0;
	NeighboursPulled = 0;
	// AND THE CROWS THIS ACTIVATION SENT, AND WHEN THE LAST WENT. Issue #2885, the Death Crossbow draft's C2.
	CrowsSent = 0;
	LastCrowAt = -1.0;

	// AND THE STORE STARTS EMPTY, for the same reason. Martyr's Ember holds "40%
	// of all damage you take WHILE IT LASTS", so what was held during the last
	// ten seconds is not carried into the next ten. Issue #1162.
	Stored = 0.0f;
	StoreSpent = 0.0f;
	ShowHowFullItIs();

	// AND THE PINNED COUNT IS TAKEN IN THE SAME SWEEP, for the same reason and at
	// the same moment. The Spear's Held Fast: "you deal 10% more damage for every
	// enemy you currently have pinned". One search of the radius answers both
	// questions, where asking separately would walk the same enemies twice for a
	// skill that states only one of the two sources.
	CountTheEnemiesAround();

	// AND A ROW MAY PLANT THE BUFF AS A BANNER WHERE IT IS CAST, decided before the grants are laid (War Shout's skill
	// enchantment, WAR-GS-P-2, 2026-12-19). The caster stands at the banner as it goes up. See
	// `BuffPlantedAsBannerMetresStat`.
	BannerReachCm = BannerReachCmWithRows();
	bBannerThisUse = BannerReachCm > 0.0f;
	BannerAt = CastOrigin();
	bCasterAtTheBanner = false;

	GrantIncrease();

	// AND WHAT THE ROW'S `Grants` STATES, for as long as the buff runs. W6, the War weapon skills (issue #2972): Battle
	// Rage's "increasing your damage by 15% and your attack speed by 20%". Taken off in `EndAbility`.
	LayGrants();

	// AND A ROW THAT TAUNTS TAUNTS THE ENEMIES NEAR, ONCE, AT THE CAST. The War Warhammer's Warcry (issue #2972): "taunts
	// all enemies within 10 meters to attack you for 5 seconds". After the grants, so a taunted enemy's first blow meets
	// the 20% less damage taken already laid.
	TauntsLandedAtCast = 0;
	TauntWhatIsNear();

	// AND WHAT A ROW STATING `AllyRadius` LAYS ON THE ALLIES NEAR ITS CASTER, ONCE, AT THE CAST, for as long as it runs:
	// War Shout's half of the bonus, Fortress's 30% less damage, Phalanx Stance's gadgets (the War weapon skills' slice
	// WS4b, issue #2972, P7 and P8). Taken back in `EndAbility`. AND THIS ACTIVATION'S REFLECTED TALLY STARTS AT NOUGHT.
	BlockedDamageReflected = 0.0f;
	// UNLESS THE BUFF IS PLANTED AS A BANNER: then whoever stands within the banner's reach takes the whole bonus,
	// re-checked as they move, and nobody else takes any (WAR-GS-P-2). See `RaiseTheBanner`.
	if (bBannerThisUse)
	{
		RaiseTheBanner();
	}
	else
	{
		HelpAlliesAtTheCast(Lasts);
	}

	// AND ITS GADGETS NEAR FIRE AT EVERYTHING IN THEIR REACH, WHEN A ROW SAYS SO, after they have been given what the buff
	// gives them (Phalanx Stance's skill enchantment, WAR-SPR-P-1, 2026-12-21).
	FireTheGadgetsVolley();

	// AND A ROW THAT LEAVES TRAPS IN A RING LEAVES THEM NOW, ONCE, round where the use is cast: the War Dagger's Death by a
	// Thousand Cuts, "Scatter 5 proximity mines in a ring around yourself" (slice WS4c, issue #2972, P18). After the
	// grants, as the sentence orders "scatter ... and enter a frenzied evasive state" with nothing between them. What is
	// left of the ring is ended in `EndAbility` (P19, P20).
	RingTrapsThisCast.Reset();
	LeaveTrapsInARing();

	// AND A ROW STATING GROUND LAYS IT NOW, ONCE, AT ITS CASTER'S FEET (the War weapon skills' slice WS4d, issue #2972,
	// P14): the War Dagger's Smoke Bomb, "Hurl a smoke bomb at your feet, creating a cloud that Cripples enemies in it".
	// Where the use is cast, as a ring is laid; the row's own `GroundRadius`, `GroundDuration` and `GroundPercent`, through
	// `LeaveGroundAt`, so the zone carries the row's `Effect` at its `EffectMagnitude` for its `EffectDuration`
	// (`LeaveZoneAlong`) and sweeps the caster's enemies alone. The effect is therefore NOT granted to the caster below.
	//
	// AND A ROW MAY THROW THE GROUND, AND THE CASTER BLINKS AFTER IT: "Your Smoke Bomb is thrown up to 10 metres and you
	// blink into the cloud" (WAR-DAG-P-4, issue #3115, accepted by the coordinating session 2026-12-10). The ground lands
	// where `ThrownLandingWithin` puts it, over whatever stands between. The caster then blinks there with the swept move
	// every blink makes, so A WALL STOPS THE BLINK AND NOT THE CLOUD (ruled 2026-12-10, option (a)); Path of Exile's Smoke
	// Mine likewise leaves its cloud when its teleport fails. ONE CLOUD, moved to the landing, as the row names one. A
	// GADGET'S FREE REPEAT (`bFreeRepeatHasOrigin`) THROWS FROM THE GADGET AND NOBODY BLINKS: the gadget does not move,
	// and the player is not where the cast is from. Everything above this line used the cast origin, before any blink.
	FVector CloudAt = CastOrigin();
	const float GroundThrownCm = Params.LeavesGround() ? BuffGroundThrownCm() : 0.0f;
	if (GroundThrownCm > 0.0f)
	{
		CloudAt = ThrownLandingWithin(GroundThrownCm);
		const FVector BlinkedFrom = Self->GetActorLocation();
		if (!bFreeRepeatHasOrigin)
		{
			BlinkTheCasterTo(CloudAt);
		}
		const FVector BlinkedTo = Self->GetActorLocation();
		UE_LOG(LogCataclysm, Log,
			TEXT("'%s' threw its ground to (%.0f, %.0f, %.0f); its caster went from (%.0f, %.0f, %.0f) to (%.0f, %.0f, %.0f)."),
			*SkillName, CloudAt.X, CloudAt.Y, CloudAt.Z, BlinkedFrom.X, BlinkedFrom.Y, BlinkedFrom.Z, BlinkedTo.X,
			BlinkedTo.Y, BlinkedTo.Z);
	}
	CloudThisCast = Params.LeavesGround() ? LeaveGroundAt(CloudAt) : nullptr;

	// AND A ROW STATING A WALL RAISES IT NOW, ONCE (slice WS4d, P13): the War Shield's Shield Wall.
	WallThisCast = nullptr;
	RaiseItsWall();
	DrawWhoItShelters();

	// AND A BONUS SCALING BY THE FERVOUR HELD FOLLOWS IT FOR AS LONG AS THE BUFF RUNS. Issue #2885, the Death draft's
	// N7, slice DS3: the Sword's Cold Blood, "your hits deal 1% more damage for every 4 Fervour you hold". "Hold" is
	// now, so the bonus granted above is put back each time the pool crosses a whole point, unlike Burning Wrath's
	// count, which its sentence fixes at the cast ("currently burning").
	if (UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Fervour")))
	{
		WatchTheFervourHeld();
	}

	// GRANTED ONLY IF THE SKILL NAMES AN EFFECT, and neither designed self buff
	// does: the design gives Burning Wrath and Martyr's Ember a duration and a
	// magnitude but never names the buff, so there is no status in the Buffs
	// sheet for either and no tag to grant. The magnitude no longer depends on
	// this: it is a stat modifier on the caster, not a tag anything reads.
	//
	// AND NOT TO ITS HOLDER WHEN THE ROW LAYS IT WITH EVERY BLOW. Issue #2885, the Death draft's N17, slice DS4: the
	// Spear's Grim Reach names `Effect=Cripple` for what its holder's hits lay, and granted here it would Cripple the
	// player, as the draft and slice DS2's entry both warned. `NoteBlowLanded` lays it on what each blow hits instead.
	//
	// AND NOT WHEN THE ROW LAYS IT THROUGH ITS GROUND (the War weapon skills' slice WS4d, issue #2972, P14): Smoke Bomb's
	// `Effect=Cripple` is what its cloud lays on the enemies standing in it, laid above, and granted here it would Cripple
	// the player, as the WS4 plan's lesson 9 warned.
	if (!Params.bEveryBlow && !Params.LeavesGround())
	{
		UCataclysmSkillEffects::ApplyTagForDuration(
			Self, Self, UCataclysmSkillShapes::StatusTagFor(Params.Effect),
			Lasts);
	}

	// AND A ROW WRITING `Effect=RandomBuff` DRAWS ONE BUFF FROM THE GAME'S OWN POOL, for as long as this buff lasts.
	// Issue #2580, [N5], the Chaos Whip's Loaded Dice: "gain one buff drawn at random from every buff there is, for 8
	// seconds". THE POOL IS REUSED, NOT COPIED: `HoldARandomBuff` is the draw the Shard of Anarchy set and Chaotic
	// Barrier make, from `RandomBuffTable`, with its pin, its Touch of Nothing refusal and its one-buff-at-a-time rule.
	// Only the seconds are this row's. The name above resolves to no tag, so the line above lays nothing for it.
	if (DrawsARandomBuff())
	{
		if (UCataclysmAbilitySystemComponent* Drawing =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)))
		{
			Drawing->HoldARandomBuff(NAME_None, Lasts);
		}
	}

	// AND A ROW THAT SETS THE BUFF ON AN ENEMY SETS IT THERE, for the buff's whole time (Hemlock, DTH-FST-P-3).
	SetOnTheAimedEnemy();

	// AND ITS OWN EFFECT ON THE BODY FOR AS LONG AS IT LASTS, which `EndAbility` ends however the buff stops.
	FCataclysmSkillVisuals::EndLasting(LastingEffects);
	const ACataclysmMinion* const Giver = CastingDevice();
	// ONE A GADGET HOLDS ROUND ITSELF (`bHeldByItsGadget`) TOO, each time the user comes into its circle; the circle shows how long it lasts.
	if (Giver && Self && DrawsItsOwnEffects())
	{
		// GIVEN BY A TRAP OR A GADGET (2026-12-23): it is stamped out of the ground where that casts it, and runs from there to the user, whose
		// own body and weapon show nothing but its arrival.
		FCataclysmVisualPlace Stamped;
		Stamped.At = Stamped.Toward = CastOrigin();
		Stamped.Body = Self;
		Stamped.bFromADevice = true;
		FCataclysmSkillVisuals::Play(Self, LooksAs(), ECataclysmVisualMoment::Stamp, TypeItsEffectsAreDrawnAs(), Stamped);
		if (!FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Stamp))
		{
			FCataclysmSkillVisuals::PlayForADevice(Self, ECataclysmVisualMoment::DeviceStrikes, Giver->GetActorLocation(), Self->GetActorLocation(), 0.0f, 1.0f, nullptr,
												   TypeItsEffectsAreDrawnAs());
		}
		FCataclysmSkillVisuals::PlayForADevice(Self, ECataclysmVisualMoment::DeviceGives, Giver->GetActorLocation(), Self->GetActorLocation(), 0.0f, 1.0f, nullptr,
												   TypeItsEffectsAreDrawnAs());
		FCataclysmSkillVisuals::PlayForADevice(Self, ECataclysmVisualMoment::DeviceGiven, Self->GetActorLocation(), Self->GetActorLocation(), 0.0f, 1.0f, Self,
											   TypeItsEffectsAreDrawnAs());
	}
	else if (!Giver)
	{
		const float Begins = HowFullItsBlowIs();
		LastingEffects = FCataclysmSkillVisuals::BeginLasting(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::While, Begins);
		LastingEffects.Append(FCataclysmSkillVisuals::BeginOnWeaponAndShoulders(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), Begins));
		// AND ITS STANCE, for a buff that runs out. NOT FOR ONE HELD AS AN AURA, which stays on for as long as the player likes.
		if (!bHoldsAsAura)
		{
			HoldItsMovement();
		}
		else
		{
			LastingEffects.Append(FCataclysmSkillVisuals::BeginLasting(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::HeldOn, Begins));
		}
	}
	SizeItsFlames();
	if (const ACharacter* const Glowing = Cast<ACharacter>(Self);
		Glowing && !Giver && DrawsItsOwnEffects() && FCataclysmSkillBodies::Heats(LooksAs()))
	{
		FCataclysmSkillBodies::Heat(*Glowing, TypeItsEffectsAreDrawnAs());
		bHeatedTheBody = true;
	}

	if (UWorld* World = Self->GetWorld())
	{
		// A GADGET'S AURA RUNS FOR AS LONG AS THE GADGET HOLDS THE PLAYER, and has no finish either (2026-12-23). It reserves
		// nothing: the gadget has its own reserve.
		if (Params.bHeldByItsGadget)
		{
			World->GetTimerManager().SetTimer(
				GadgetHoldTimer, this, &UCataclysmSelfBuffSkill::EndWhenItsGadgetLetsGo,
				GadgetHoldCheckEverySeconds, /*bLoop=*/true);
		}
		// HELD AS AN AURA, IT HAS NO FINISH (DEM-GAX-P-5, 2026-12-19): it holds the Aura slot's reservation from now until
		// it is turned off, as `UCataclysmAuraSkill::ActivateAbility` holds one, and takes its burning count again every
		// second. `CheckCost` has already found the room. The timed buff otherwise, as before.
		else if (bHoldsAsAura)
		{
			bHeldAsAura = true;
			bKeyReleasedSinceHeld = false;
			bTookAuraReservation = false;
			if (UCataclysmAbilitySystemComponent* Reserving = Cast<UCataclysmAbilitySystemComponent>(
					ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr))
			{
				Reserving->HoldAuraReservation(this, Handle, ManaReservationFor(Reserving),
											   ManaPoolBecomesHealth(Reserving));
				bTookAuraReservation = true;
			}
			World->GetTimerManager().SetTimer(
				HeldRecountTimer, this, &UCataclysmSelfBuffSkill::RetakeTheBurningCount,
				HeldRecountEverySeconds, /*bLoop=*/true, /*InFirstDelay=*/HeldRecountEverySeconds);
		}
		else if (bLastsUntilMovedThisUse)
		{
			// A USE THAT LASTS UNTIL ITS CASTER MOVES HAS NO FINISH TIMER: a check every tenth of a second ends it instead
			// (Fortify's skill enchantment, WAR-2HXB-P-4, 2026-12-19). See `BuffLastsUntilYouMoveStat`.
			World->GetTimerManager().SetTimer(
				MovedCheckTimer, this, &UCataclysmSelfBuffSkill::EndIfMoved,
				MovedCheckEverySeconds, /*bLoop=*/true);
		}
		else
		{
			World->GetTimerManager().SetTimer(
				FinishTimer, this, &UCataclysmSelfBuffSkill::Finish,
				Lasts, /*bLoop=*/false);
		}

		// AND A ROW THAT STATES AN `Interval` REPEATS WHILE IT RUNS. The Spear's
		// Held Fast: "any pinned enemy within 12 meters is set alight again each
		// second it is held." Idle for every other self buff, none of which
		// states one.
		//
		// FIRST FIRING A FULL INTERVAL IN RATHER THAN AT ONCE, which is what the
		// burning ground and the aura both do and for the same reason: "again
		// each second it is held" describes what happens while it runs, not a
		// tick in the instant it goes up.
		if (Params.Interval > 0.0f)
		{
			World->GetTimerManager().SetTimer(
				RepeatTimer, this, &UCataclysmSelfBuffSkill::RepeatTick,
				Params.Interval, /*bLoop=*/true,
				/*InFirstDelay=*/Params.Interval);
		}

		// AND THE COILS LOOK FOR SHOTS TO CATCH, for a row of `BuffCatchesProjectilesMetresStat` (Coil of Embers,
		// DEM-WHP-P-6, 2026-12-18), every `CatchEverySeconds` while the buff runs.
		if (CatchesProjectilesCmWithRows() > 0.0f)
		{
			World->GetTimerManager().SetTimer(
				CatchTimer, this, &UCataclysmSelfBuffSkill::CatchShots,
				CatchEverySeconds, /*bLoop=*/true);
		}

		// AND THE STORE LOOKS FOR A SHOT TO SWALLOW, for a row of `BuffSwallowsAShotWithinMetresStat` (VOI-GS-P-2), as often.
		if (FromWornRows(BuffSwallowsAShotWithinMetresStat) > 0.0f)
		{
			World->GetTimerManager().SetTimer(
				SwallowTimer, this, &UCataclysmSelfBuffSkill::SwallowAShot,
				CatchEverySeconds, /*bLoop=*/true);
		}

		// AND A ROW WHOSE BONUS GROWS WITH TIME COUNTS ITS OWN SECONDS. The
		// Greatsword's Unbroken: "you gain 5% more damage every second".
		//
		// A SEPARATE TIMER FROM THE REPEAT ABOVE, AND ONE SECOND RATHER THAN
		// `Interval`. The row says "every second", and `Interval` already
		// means something else on this shape, so a buff may state both and
		// they do not interfere.
		//
		// FIRST FIRING A SECOND IN, because no time has passed at the moment
		// the buff goes up and the row pays for seconds held rather than for
		// casting it.
		if (UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Second")))
		{
			World->GetTimerManager().SetTimer(
				SecondTimer, this, &UCataclysmSelfBuffSkill::SecondPassed,
				1.0f, /*bLoop=*/true, /*InFirstDelay=*/1.0f);
		}
	}
	else
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

void UCataclysmSelfBuffSkill::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// HERE AND NOT IN Finish, because Finish is only the timer's route out. A
	// buff can also end because the ability was cancelled, because the avatar
	// died, or because the ability system was cleared, and an increase left
	// behind by any of those would last until the character was destroyed.
	//
	// AND THE FERVOUR IS NO LONGER FOLLOWED, FIRST, for the same reason: a binding left on the pool would put the
	// increase back after it was taken off. Issue #2885, N7.
	StopWatchingTheFervourHeld();
	if (AActor* const Its = LastingEffects.IsEmpty() ? nullptr : Avatar(); Its && !bWasCancelled)
	{
		// ITS END, as strong as what is left of it.
		DrawItsOwnEffects(ECataclysmVisualMoment::Finish, Its->GetActorLocation(), Its->GetActorLocation(), Its);
	}
	FCataclysmSkillVisuals::EndLasting(LastingEffects);
	// ONLY THE GLOW THIS BUFF LAID: one that a trap or a gadget gave laid none, and the player's own may still be running.
	if (const ACharacter* const Glowing = bHeatedTheBody ? Cast<ACharacter>(Avatar()) : nullptr)
	{
		FCataclysmSkillBodies::EndHeat(*Glowing);
	}
	bHeatedTheBody = false;
	RevokeIncrease();
	// AND THE BANNER IS TAKEN DOWN FIRST, so nothing lays a grant again after the grants are lifted (WAR-GS-P-2).
	TakeDownTheBanner();
	// AND WHAT THE ROW'S `Grants` LAID, for the same reason: a grant left behind would outlast the buff. W6, issue #2972.
	LiftGrants();
	// AND WHAT IT LAID ON ITS ALLIES AT THE CAST, for the same reason, a gadget's raised health lowered again (slice WS4b).
	LetAlliesGo();
	// AND THE RING OF TRAPS IT LEFT, AFTER THE GRANTS ARE LIFTED: each still standing set back to its ailment's normal
	// damage, then set off where it stands, as the row says (slice WS4c, P19 and P20). Death by a Thousand Cuts' "When the
	// frenzy ends, any remaining mines detonate simultaneously", a cancel included.
	EndTheRing();
	// AND AN ENEMY IT WAS SET ON HOLDS IT NO LONGER (Hemlock, DTH-FST-P-3), however the buff ends.
	UCataclysmAilments::ClearChanceSetBy(this);
	SetOnEnemyThisCast.Reset();
	// ONLY A BUFF THAT WENT UP LEAVES ANYTHING BEHIND AS IT ENDS, asked before the figure is cleared: a cast Touch of Nothing
	// refused ends without ever lasting (DTH-SPR-P-4).
	const bool bWentUp = LastsThisCast > 0.0f;
	LastsThisCast = 0.0f;

	// AND THE REPEAT STOPS FOR THE SAME REASON. A looping timer left running
	// would go on setting things alight after the buff was cancelled, the
	// character died, or the ten seconds ran out -- for ever, because nothing
	// else clears it. The finish timer needs no such line: it does not loop and
	// firing it again is what ends the ability anyway.
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RepeatTimer);

		// AND THE PER-SECOND TALLY STOPS FOR THE SAME REASON. A looping timer
		// left running would go on raising a bonus after the buff was
		// cancelled, the character died, or its duration ran out.
		World->GetTimerManager().ClearTimer(SecondTimer);

		// AND THE CUTS END WITH THE BUFF, AND THE COILS CATCH NO MORE (DEM-AXE-P-6 and DEM-WHP-P-6, 2026-12-18).
		World->GetTimerManager().ClearTimer(CutTimer);
		World->GetTimerManager().ClearTimer(CatchTimer);
		World->GetTimerManager().ClearTimer(SwallowTimer);

		// AND A BUFF HELD AS AN AURA COUNTS NO MORE (DEM-GAX-P-5, 2026-12-19).
		World->GetTimerManager().ClearTimer(HeldRecountTimer);

		// AND NOTHING ASKS WHETHER THE CASTER MOVED (WAR-2HXB-P-4).
		World->GetTimerManager().ClearTimer(MovedCheckTimer);

		// NOR WHETHER ITS GADGET STILL HOLDS THEM (2026-12-23).
		World->GetTimerManager().ClearTimer(GadgetHoldTimer);
	}
	ClearCuts();

	// AND THE RESERVATION A BUFF HELD AS AN AURA TOOK IS GIVEN BACK AT ONCE, HERE, where every way it stops meets: the
	// second press, a cancel, its holder's death, or the holder letting it go because it no longer fits
	// (`ReleaseAurasThatNoLongerFit`), as `UCataclysmAuraSkill::EndAbility` gives an aura's back. DEM-GAX-P-5.
	if (bTookAuraReservation)
	{
		if (UCataclysmAbilitySystemComponent* Reserving = Cast<UCataclysmAbilitySystemComponent>(
				ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr))
		{
			Reserving->ReleaseAuraReservation(this);
		}
		bTookAuraReservation = false;
	}
	bHeldAsAura = false;

	// AND A USE WHOSE COOLDOWN WAITED FOR ITS END STARTS IT NOW, however it ended (Fortify's skill enchantment,
	// WAR-2HXB-P-4, 2026-12-19): moved, cancelled, refused by Touch of Nothing, or ended by a death. Once, and before
	// the base ends the use, while its actor info is still its own, as a held rack's (DEM-AXE-U-5).
	if (bCooldownWaitsForTheEnd)
	{
		bCooldownWaitsForTheEnd = false;
		bStartingTheCooldownAtTheEnd = true;
		ApplyCooldown(Handle, ActorInfo, ActivationInfo);
		bStartingTheCooldownAtTheEnd = false;
	}
	bLastsUntilMovedThisUse = false;

	// AND THE GRIP SLIDES BACK, for a row stating it (Grim Reach's skill enchantment, DTH-SPR-P-4, 2026-12-21), however the
	// buff ended. Before the base ends the use, while its actor info is still its own.
	if (bWentUp)
	{
		SlideTheGripBack();
		DragAtItsEnd();
		BurstTheStoreAtItsEnd();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility,
					  bWasCancelled);

	// AFTER THE BASE, WHICH STOPS EVERY TIMER OF THE ABILITY'S: its allies are let go by now, and its wall may stand on.
	DrawWhoItShelters();
}

void UCataclysmSelfBuffSkill::Finish()
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

const TCHAR* UCataclysmSelfBuffSkill::BuffPotencyStat = TEXT("buff_potency");

float UCataclysmSelfBuffSkill::MorePotent(const AActor* Caster, const FGameplayTagContainer& Tags, float Figure)
{
	if (Figure <= 0.0f)
	{
		return Figure;
	}

	// THE FIGURE IS WHAT THE ROWS APPLY TO, as `UCataclysmAuraSkill::
	// MoreEffective` hands its stat a figure of the aura's. So the stat needs no
	// base, and a caster with no row is handed its figure back.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Caster));
	if (!Asking)
	{
		return Figure;
	}
	return FMath::Max(0.0f, Asking->StatAppliedTo(FName(BuffPotencyStat), Tags, Figure));
}

float UCataclysmSelfBuffSkill::FlameSizeFor(int32 Units)
{
	return 1.0f + FMath::Clamp(Units, 0, 8) * 0.12f;
}

void UCataclysmSelfBuffSkill::ShowOnThePinned(AActor& Held) const
{
	const AActor* const Self = Avatar();
	if (Self && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Pinned))
	{
		const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
		FCataclysmSkillVisuals::BeginWound(*Self, Held, LooksAs(), TypeItsEffectsAreDrawnAs(), Held.GetActorLocation(), MakeArrayView(&Pin, 1),
										   ECataclysmVisualMoment::Pinned);
	}
}

void UCataclysmSelfBuffSkill::SizeItsFlames()
{
	for (const TWeakObjectPtr<UObject>& One : LastingEffects)
	{
		// THE FIRE ON THE WEAPON AND THE SHOULDERS, which alone keeps its own size: "larger for every enemy that burns near you".
		if (UFXSystemComponent* Flames = Cast<UFXSystemComponent>(One.Get()); Flames && Flames->IsUsingAbsoluteScale())
		{
			Flames->SetWorldScale3D(FVector(FlameSizeFor(UnitsGranted)));
		}
	}
	ShowHowFullItIs();
}

void UCataclysmSelfBuffSkill::ShowHowFullItIs() const
{
	if (LastingEffects.IsEmpty() && !DrawsItsOwnEffects())
	{
		return;
	}
	if (const TOptional<float> Full = HowFullItIs())
	{
		FCataclysmSkillVisuals::SetStrength(LastingEffects, Full.GetValue());
	}
}

TOptional<float> UCataclysmSelfBuffSkill::HowFullItIs() const
{
	if (Params.StoresFromHitTaken > 0.0f)
	{
		const float Ceiling = StoreCeiling();
		return Ceiling > 0.0f ? Stored / Ceiling : 0.0f;
	}
	if (const TArray<FString> Counted = UCataclysmShapeParamRows::ListWords(Params.ScalingSource); !Counted.IsEmpty())
	{
		return FMath::Min(static_cast<float>(UnitsGranted) / (Counted.Contains(TEXT("Fervour")) ? 100.0f : 8.0f), 1.0f);
	}
	return {};
}

void UCataclysmSelfBuffSkill::GrantIncrease()
{
	GrantedIncrease = 0.0f;
	GrantedScope = FGameplayTag();

	// TWO SOURCES ARE COUNTED AND THEY ARE COUNTED DIFFERENTLY. `Burning` is a
	// number taken once, when the buff goes up, because Burning Wrath's sentence
	// says "currently burning" at that moment. `Kill` is a running tally,
	// because Butcher's Heat says "every enemy you kill while it lasts". Every
	// other source answers zero and grants nothing, rather than silently
	// counting the wrong thing; see the note on ScalingSource in
	// CataclysmSkillShape.h.
	const int32 Units = ScalingCount();
	UnitsGranted = Units;
	SizeItsFlames();
	if (Params.MoreDamagePer <= 0.0f || Units <= 0)
	{
		// No increase to grant. Burning Wrath with nothing alight nearby is the
		// ordinary case, not a fault: the skill is written to be worth using
		// only after something has been set on fire. Butcher's Heat before its
		// first kill is the same case.
		return;
	}

	UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Avatar()));
	if (!AbilitySystem)
	{
		return;
	}

	// THE MULTIPLICATIVE BUCKET, CHANGED 2026-09-01. Burning Wrath reads "4%
	// more damage for every enemy currently burning", and "more" is this
	// project's word -- section VI's -- for a multiplier that applies separately
	// rather than joining the additive sum. In the additive bucket the buff
	// competed with every gear affix the character wore, which is what made a
	// kill-fed or count-fed ramp feel like nothing.
	//
	// AND MORE OF IT WHEN A ROW MAKES THE CASTER'S BUFFS MORE POTENT. Ruled
	// 2026-10-13: "Buff effects you apply are 20%-40% more potent". Settled each
	// time the bonus is granted: at the cast, and again at each kill or second
	// that moves it. A buff already running when the row goes on or comes off
	// keeps its figure until then. `GrantedIncrease` below is the raised figure,
	// so the copy `UCataclysmSharedBuffs::Step` gives allies is the caster's
	// raised figure, and that step asks the ally nothing.
	FCataclysmStatModifier Modifier;
	Modifier.Bucket = ECataclysmStatBucket::More;
	Modifier.Source = ECataclysmModifierSource::SkillBuff;
	Modifier.Value = MorePotent(Avatar(), SkillTags, Params.MoreDamagePer * Units);

	// SCOPED TO NOTHING, SO IT RAISES ALL DAMAGE. Ruled 2026-10-25 (Q-P2, Q-B1)
	// on the owner's "Make them generic": Burning Wrath carries Element.Demonic
	// and its More reaches a skill of every element, as Butcher's Heat's,
	// Unbroken's and Held Fast's do. Until then the modifier required the
	// skill's own element. `GrantedScope` stays empty, so the copy
	// `UCataclysmSharedBuffs::Step` gives allies is unscoped too.
	IncreaseHandle = AbilitySystem->AddStatModifier(Modifier);
	if (IncreaseHandle == 0)
	{
		GrantedScope = FGameplayTag();
		return;
	}

	GrantedIncrease = Modifier.Value;
	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' granted %.0f%% more damage scoped to %s, from %d of '%s', "
			 "for %.1fs."),
		*SkillName, GrantedIncrease,
		GrantedScope.IsValid() ? *GrantedScope.ToString() : TEXT("everything"),
		Units, *Params.ScalingSource, TotalDuration);
}

int32 UCataclysmSelfBuffSkill::ScalingCount() const
{
	// EVERY SOURCE LISTED, their counts added (issue #3098), as `UCataclysmSkillTemplate::ScalingUnits` adds units.
	int32 Count = 0;
	for (const FString& Source : UCataclysmShapeParamRows::ListWords(Params.ScalingSource))
	{
		Count += ScalingCountOf(Source);
	}
	return Count;
}

int32 UCataclysmSelfBuffSkill::ScalingCountOf(const FString& Source) const
{
	if (Source.Equals(TEXT("Burning"), ESearchCase::IgnoreCase))
	{
		return BurningEnemiesAtCast;
	}
	// W10 (issue #2972): the bleeding enemies counted at the cast.
	if (Source.Equals(TEXT("Bleeding"), ESearchCase::IgnoreCase))
	{
		return BleedingEnemiesAtCast;
	}
	if (Source.Equals(TEXT("Kill"), ESearchCase::IgnoreCase))
	{
		return KillsCounted;
	}

	if (Source.Equals(TEXT("Pinned"), ESearchCase::IgnoreCase))
	{
		return PinnedEnemiesAtCast;
	}

	// AND `Second` IS A TALLY THAT CLIMBS ON ITS OWN. The Greatsword's Unbroken:
	// "while you do not move you gain 5% more damage every second". It is the
	// first source counting something the world does rather than something the
	// player did, which is why it needs a timer of its own: `Burning` is read
	// once at the cast, `Kill` and `Pinned` are told when they change, and
	// nothing tells anybody that a second has gone by.
	if (Source.Equals(TEXT("Second"), ESearchCase::IgnoreCase))
	{
		return SecondsHeld;
	}

	// AND `Fervour` IS WHAT IS HELD NOW, IN WHOLE POINTS. Issue #2885, the Death draft's N7, slice DS3: the Sword's Cold
	// Blood, `MoreDamagePer=0.25; ScalingSource=Fervour`, so 100 held is 25% more. Read afresh each time the bonus is
	// put back, which `RecountItsUnits` does whenever the count has moved.
	if (Source.Equals(TEXT("Fervour"), ESearchCase::IgnoreCase))
	{
		return FMath::FloorToInt(FervourHeldBy(Avatar()));
	}

	// One of the sources nothing counts. A buff naming one grants nothing, which
	// is the safe answer: the alternative is a number taken from whatever
	// happened to be to hand.
	return 0;
}

void UCataclysmSelfBuffSkill::WatchTheFervourHeld()
{
	StopWatchingTheFervourHeld();

	UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Avatar());
	if (!AbilitySystem || !AbilitySystem->GetSet<UCataclysmClassResourceAttributeSet>())
	{
		// NO POOL TO FOLLOW, so the bonus granted at the cast, nought, stands.
		return;
	}

	FervourChangedHandle = AbilitySystem->GetGameplayAttributeValueChangeDelegate(
		UCataclysmClassResourceAttributeSet::GetClassResourceAttribute())
		.AddUObject(this, &UCataclysmSelfBuffSkill::FervourChanged);
	FervourWatched = AbilitySystem;
}

void UCataclysmSelfBuffSkill::StopWatchingTheFervourHeld()
{
	if (UAbilitySystemComponent* Watched = FervourWatched.Get())
	{
		if (FervourChangedHandle.IsValid())
		{
			Watched->GetGameplayAttributeValueChangeDelegate(
				UCataclysmClassResourceAttributeSet::GetClassResourceAttribute())
				.Remove(FervourChangedHandle);
		}
	}
	FervourChangedHandle.Reset();
	FervourWatched.Reset();
}

void UCataclysmSelfBuffSkill::FervourChanged(const FOnAttributeChangeData& Change)
{
	// The pool has already moved when this is heard, so `ScalingCount` reads the new figure.
	RecountItsUnits();
}

void UCataclysmSelfBuffSkill::RecountItsUnits()
{
	// ONLY WHILE THE BUFF RUNS, AND ONLY WHEN THE COUNT HAS MOVED: Fervour counts in whole points, so a fraction gained or
	// spent inside one leaves the bonus where it is.
	if (!IsActive() || ScalingCount() == UnitsGranted)
	{
		return;
	}
	RevokeIncrease();
	GrantIncrease();
}

void UCataclysmSelfBuffSkill::SecondPassed()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}

	// "THE WHOLE BONUS IS LOST THE INSTANT YOU TAKE A STEP", AND THE BONUS IS
	// WHAT IS LOST RATHER THAN THE SKILL. Unbroken lasts ten seconds and its own
	// sentence keeps them: what a step costs is the tally, so standing still
	// again builds it back from nothing. Ending the whole skill on one accidental
	// step is a harsher reading than the row asks for, and the Greatsword's other
	// rows show it has words for that when it means it -- Backswing says "loses
	// the swing entirely".
	//
	// `Requires=Stationary` IS WHAT ASKS. The same key is judged once before the
	// cast, in `RequirementsAreMet`, whose comment has said since it was written
	// that only the casting half is judged there. This is the other half.
	if (RequiresCondition(TEXT("Stationary"))
		&& !Self->GetVelocity().IsNearlyZero())
	{
		if (SecondsHeld > 0)
		{
			UE_LOG(LogCataclysm, Verbose,
				TEXT("'%s' lost %d seconds of bonus to a step."),
				*SkillName, SecondsHeld);
		}

		SecondsHeld = 0;
	}
	// AND A GADGET'S AURA, WHICH HAS NO END, GROWS NO FURTHER THAN A WHOLE USE OF THE SKILL WOULD (2026-12-23): Unbroken's ten
	// seconds, 50%. A judgement: the aura may stand for a whole fight, and 5% a second with no end would outgrow everything.
	else if (!Params.bHeldByItsGadget || SecondsHeld + 1 <= FMath::RoundToInt(TotalDuration))
	{
		++SecondsHeld;
	}

	// PUT BACK RATHER THAN ADJUSTED, which is what `NoteKill` below does and for
	// the reason it records: a stat modifier is held by a handle and has no route
	// to change its value in place, so moving the bonus means taking the old one
	// off and putting the new one on. `GrantIncrease` reads the tally through
	// `ScalingCount` and grants nothing at all when it is zero.
	RevokeIncrease();
	GrantIncrease();
}

void UCataclysmSelfBuffSkill::NoteKill()
{
	NoteKillOf(nullptr);
}

void UCataclysmSelfBuffSkill::NoteKillOf(const AActor* Victim)
{
	// BATTLE RAGE'S REFILL, HEARD HERE BESIDE BUTCHER'S HEAT'S TALLY, and before the line below that returns for a buff
	// counting no kills: Battle Rage counts none, it only starts its time again. Issue #2972.
	if (Params.bKillRefreshesDuration)
	{
		RefreshDurationForAKill();
	}

	if (!UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Kill")))
	{
		return;
	}

	// "KILLS NO LONGER ADD TIME BY THEMSELVES: EACH DROPS A BURNING CUT" (Butcher's Heat's row, DEM-AXE-P-6, 2026-12-18):
	// with the row and a body to drop it by, the kill leaves a cut where the enemy died, and the tally and the time below
	// wait for the cut to be taken (`LookAtTheCuts`). A kill told with no victim counts as it would without the row.
	const float CutSeconds = CutLastsSecondsWithRows();
	const bool bDropsACut = CutSeconds > 0.0f && IsValid(Victim);
	if (bDropsACut)
	{
		if (UWorld* World = GetWorld())
		{
			FKillCut Cut;
			Cut.At = Victim->GetActorLocation();
			Cut.GoesAt = World->GetTimeSeconds() + CutSeconds;
			// AND DRAWN WHERE IT LIES, so the player can see what to walk over: a ring of the pick-up reach, in a colour
			// no element is drawn in. Ruled by the coordinating session 2026-12-18.
			Cut.Mark = ACataclysmTelegraphMarker::ShowAuraRing(GetAvatarActorFromActorInfo(), Cut.At, CutPickUpCm,
															   CutMarkColourHex);
			// AND THE CUT ITSELF, which glows on the floor inside that ring (2026-12-23).
			if (const AActor* const Self = Avatar())
			{
				Cut.Look = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::LeftBehind, Cut.At,
																 CutDrawnCm);
			}
			Cuts.Add(Cut);
			LastCutAt = Cut.At;
			if (!World->GetTimerManager().IsTimerActive(CutTimer))
			{
				World->GetTimerManager().SetTimer(CutTimer, this, &UCataclysmSelfBuffSkill::LookAtTheCuts,
												  CutCheckEverySeconds, /*bLoop=*/true);
			}
		}
	}
	const bool bTheKillAddsByItself = !bDropsACut;
	if (!bTheKillAddsByItself)
	{
		return;
	}

	++KillsCounted;

	// PUT BACK RATHER THAN ADJUSTED. A stat modifier is held by a handle and has
	// no route to change its value in place, so raising the bonus means taking
	// the old one off and putting a bigger one on. `GrantIncrease` reads the new
	// tally through `ScalingCount`.
	RevokeIncrease();
	GrantIncrease();

	// AND THE HEAT LASTS LONGER. "Adds another second to the heat", said by
	// `DurationPer`, which no other row states.
	//
	// THE TIMER IS RESET TO WHAT IS LEFT PLUS THE EXTENSION, not simply extended,
	// because a timer manager has no way to add to a running timer. Reading what
	// remains and setting that plus the extra is the same thing done in the one
	// step the interface offers.
	if (Params.DurationPer <= 0.0f)
	{
		return;
	}
	LengthenBy(Params.DurationPer);
}

void UCataclysmSelfBuffSkill::LengthenBy(float Seconds)
{
	UWorld* World = GetWorld();
	if (!World || Seconds <= 0.0f)
	{
		return;
	}

	const float Remaining = World->GetTimerManager().GetTimerRemaining(FinishTimer);
	if (Remaining <= 0.0f)
	{
		// Already finishing. Lengthening a buff that has run out would bring it
		// back, which is not what "adds another second" means.
		return;
	}

	TotalDuration += Seconds;
	World->GetTimerManager().SetTimer(
		FinishTimer, this, &UCataclysmSelfBuffSkill::Finish,
		Remaining + Seconds, /*bLoop=*/false);
}

const TCHAR* UCataclysmSelfBuffSkill::KillDropsACutSecondsStat = TEXT("kill_drops_a_cut_seconds");

float UCataclysmSelfBuffSkill::CutLastsSecondsWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Butcher's Heat's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(KillDropsACutSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

void UCataclysmSelfBuffSkill::LookAtTheCuts()
{
	UWorld* World = GetWorld();
	const AActor* Self = Avatar();
	if (!World || !Self || !IsActive() || Cuts.IsEmpty())
	{
		ClearCuts();
		if (World)
		{
			World->GetTimerManager().ClearTimer(CutTimer);
		}
		return;
	}

	// "WALKING OVER ONE WITHIN 5 SECONDS ADDS 2 SECONDS AND 1% MORE": a cut whose time is up goes untaken; one within
	// reach of the caster is taken once, as one kill counted, so the bonus is the row's `MoreDamagePer` more, and the
	// buff lasts `CutAddsSeconds` longer. Measured along the floor, from the caster's own place.
	const double Now = World->GetTimeSeconds();
	const FVector Here = Self->GetActorLocation();
	for (int32 Index = 0; Index < Cuts.Num();)
	{
		if (Now >= Cuts[Index].GoesAt)
		{
			RemoveCut(Index);
			continue;
		}
		if (FVector::Dist2D(Here, Cuts[Index].At) <= CutPickUpCm)
		{
			// IT RUNS INTO THE ARMS.
			DrawItsOwnEffects(ECataclysmVisualMoment::Step, Cuts[Index].At, Here, Self);
			RemoveCut(Index);
			++CutsTaken;
			++KillsCounted;
			RevokeIncrease();
			GrantIncrease();
			LengthenBy(CutAddsSeconds);
			continue;
		}
		++Index;
	}
	if (Cuts.IsEmpty())
	{
		World->GetTimerManager().ClearTimer(CutTimer);
	}
}

void UCataclysmSelfBuffSkill::RemoveCut(int32 Index)
{
	if (!Cuts.IsValidIndex(Index))
	{
		return;
	}
	if (ACataclysmTelegraphMarker* Mark = Cuts[Index].Mark.Get())
	{
		Mark->Dismiss();
	}
	FCataclysmSkillVisuals::EndLasting(Cuts[Index].Look);
	Cuts.RemoveAt(Index);
}

void UCataclysmSelfBuffSkill::ClearCuts()
{
	while (!Cuts.IsEmpty())
	{
		RemoveCut(Cuts.Num() - 1);
	}
}

const TCHAR* const UCataclysmSelfBuffSkill::CutMarkColourHex = TEXT("FFC83D");

TArray<ACataclysmTelegraphMarker*> UCataclysmSelfBuffSkill::CutMarks() const
{
	TArray<ACataclysmTelegraphMarker*> Marks;
	for (const FKillCut& Cut : Cuts)
	{
		if (ACataclysmTelegraphMarker* Mark = Cut.Mark.Get())
		{
			Marks.Add(Mark);
		}
	}
	return Marks;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffCatchesProjectilesMetresStat = TEXT("buff_catches_projectiles_metres");

float UCataclysmSelfBuffSkill::CatchesProjectilesCmWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Coil of Embers' tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffCatchesProjectilesMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

TArray<ACataclysmProjectile*> UCataclysmSelfBuffSkill::EnemyShotsWithin(const FVector& Centre, float ReachCm) const
{
	TArray<ACataclysmProjectile*> Near;
	const AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World)
	{
		return Near;
	}
	for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
	{
		ACataclysmProjectile* Shot = *It;
		const AActor* Firer = IsValid(Shot) ? Shot->GetOwner() : nullptr;
		if (!Firer || Shot->bFinished || Shot->bCaughtByCoils || Shot->IsOnlySeen() || Firer == Self
			|| !UCataclysmTargeting::IsHostileTo(Firer, Self))
		{
			continue;
		}
		if (FVector::Dist(Shot->GetActorLocation(), Centre) <= ReachCm)
		{
			Near.Add(Shot);
		}
	}
	return Near;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffSwallowsAShotWithinMetresStat = TEXT("buff_swallows_a_shot_within_metres");
const TCHAR* UCataclysmSelfBuffSkill::BuffSwallowedShotStoresPercentStat = TEXT("buff_swallowed_shot_stores_percent");

void UCataclysmSelfBuffSkill::SwallowAShot()
{
	UWorld* World = GetWorld();
	const float ReachCm = FromWornRows(BuffSwallowsAShotWithinMetresStat) * 100.0f;
	if (!World || !IsActive() || ReachCm <= 0.0f)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (LastSwallowedAt >= 0.0 && Now - LastSwallowedAt < SecondsBetweenSwallowedShots)
	{
		return;
	}
	// ROUND WHOEVER HOLDS THE BUFF, whoever cast it, as its store bursts round them at its end.
	const AActor* Holder = Avatar();
	if (!Holder)
	{
		return;
	}
	const FVector Centre = Holder->GetActorLocation();
	ACataclysmProjectile* Nearest = nullptr;
	for (ACataclysmProjectile* Shot : EnemyShotsWithin(Centre, ReachCm))
	{
		if (!Nearest || FVector::DistSquared(Shot->GetActorLocation(), Centre)
				< FVector::DistSquared(Nearest->GetActorLocation(), Centre))
		{
			Nearest = Shot;
		}
	}
	if (!Nearest)
	{
		return;
	}
	const float SentWith = UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(Nearest->GetOwner()))
		* Nearest->DamagePercentOfAHit() / 100.0f;
	Nearest->EndCaughtByCoils();
	LastSwallowedAt = Now;
	++ShotsSwallowed;
	Stored = FMath::Min(Stored + FMath::Max(0.0f, SentWith) * FromWornRows(BuffSwallowedShotStoresPercentStat) / 100.0f,
						FMath::Max(Stored, StoreCeiling()));
	UE_LOG(LogCataclysm, Log, TEXT("'%s' swallowed a shot of %s sent with %.1f damage; its store holds %.1f."), *SkillName,
		   *GetNameSafe(Nearest->GetOwner()), SentWith, Stored);
}

void UCataclysmSelfBuffSkill::CatchShots()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float ReachCm = CatchesProjectilesCmWithRows();
	if (!Self || !World || !IsActive() || ReachCm <= 0.0f)
	{
		if (World)
		{
			World->GetTimerManager().ClearTimer(CatchTimer);
		}
		return;
	}

	// "AN ENEMY PROJECTILE THAT COMES WITHIN 3 METERS OF YOU": a live shot, one that deals something and is not only
	// seen, fired by a character hostile to the caster, so the caster's own shots and its allies' are never caught; and
	// never one a coil has caught or thrown back. Measured through the air, so a lobbed shot is caught as it passes in
	// flight. AROUND WHERE THE USE WAS CAST, the caster's own place unless a gadget's free start gave another, as the
	// coil's own pulse is (S13).
	for (ACataclysmProjectile* Shot : EnemyShotsWithin(CastOrigin(), ReachCm))
	{
		const FVector At = Shot->GetActorLocation();
		const float Speed = Shot->SpeedCmPerSecond;
		const float Radius = Shot->RadiusCm;
		UStaticMesh* Body = Shot->PlaceholderBody ? Shot->PlaceholderBody->GetStaticMesh() : nullptr;
		Shot->EndCaughtByCoils();
		++ShotsCaught;

		// "AND THROWN BACK AT THE NEAREST ENEMY": the nearest living enemy of the caster's within
		// `CaughtShotThrownWithinCm` of where it was caught; with none, it is only caught.
		const TArray<AActor*> Nearest =
			UCataclysmTargeting::FindEnemiesInSphere(World, Self, At, CaughtShotThrownWithinCm, /*MaxTargets=*/1);
		AActor* ThrownAt = Nearest.IsEmpty() ? nullptr : Nearest[0];
		DrawItsOwnEffects(ECataclysmVisualMoment::Caught, At, ThrownAt ? ThrownAt->GetActorLocation() : At);
		if (!ThrownAt)
		{
			continue;
		}

		// FROM WHERE IT WAS CAUGHT, AT THE HEIGHT OF THE ENEMY'S MIDDLE, so a rock caught high in its lob is thrown flat
		// at a body rather than over it; STRAIGHT, AT ITS OWN SPEED, SIZE AND LOOK, and turning onto that enemy alone
		// (`StrikeOnly`), so it hits once. THE CASTER'S HIT WITH THIS SKILL'S TAGS for `ThrownBackWeaponDamagePercent`,
		// ruled by the coordinating session 2026-12-18 (see its comment). Past the enemy by its body and a metre, so it
		// reaches it.
		const FVector Toward = ThrownAt->GetActorLocation();
		const FVector From(At.X, At.Y, Toward.Z);
		FVector Along = Toward - From;
		Along.Z = 0.0f;
		const float Apart = static_cast<float>(Along.Size());
		if (Apart < 1.0f)
		{
			continue;
		}
		Along /= Apart;
		const FVector To = From + Along * (Apart + UCataclysmTargeting::BodyRadiusOf(ThrownAt) + 100.0f);
		ACataclysmProjectile* Back = ACataclysmProjectile::Fire(
			Self, From, To, Radius > 0.0f ? Radius : ACataclysmProjectile::DefaultBodyRadiusCm,
			Speed > 0.0f ? Speed : CaughtShotFallbackSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false,
			ThrownBackWeaponDamagePercent, SkillTags, /*bInBurns=*/false, Body, /*InFlightSeconds=*/0.0f,
			CritChancePercent, /*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/this);
		if (Back)
		{
			Back->bCaughtByCoils = true;
			Back->StrikeOnly(ThrownAt);
			ShotsThrownBack.Add(Back);
			UE_LOG(LogCataclysm, Log, TEXT("'%s' caught a shot of %s and threw it back at %s."), *SkillName,
				   *GetNameSafe(Shot->GetOwner()), *GetNameSafe(ThrownAt));
		}
	}
}

// ==========================================================================
// Burning Wrath held as an aura: DEM-GAX-P-5
// ==========================================================================

const TCHAR* UCataclysmSelfBuffSkill::BuffHeldAsAuraStat = TEXT("buff_held_as_aura");

bool UCataclysmSelfBuffSkill::HeldAsAuraWithRows(const UAbilitySystemComponent* AbilitySystem) const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Burning Wrath's tag set.
	const UCataclysmAbilitySystemComponent* Mine = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	return Mine && Mine->StatForSkill(FName(BuffHeldAsAuraStat), SkillTags, 0.0f) > 0.0f;
}

float UCataclysmSelfBuffSkill::ReservedNow() const
{
	const UCataclysmAbilitySystemComponent* Reserving = Cast<UCataclysmAbilitySystemComponent>(
		CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr);
	return Reserving ? Reserving->AuraReservationOf(this) : 0.0f;
}

bool UCataclysmSelfBuffSkill::HasRoomToHoldAsAnAura(const UAbilitySystemComponent* AbilitySystem) const
{
	// AN AURA'S RULE, `UCataclysmAuraSkill::HasRoomToReserve`: against the maximum less what is already reserved, and
	// health keeps a point.
	const UCataclysmAbilitySystemComponent* Reserving = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Reserving)
	{
		return false;
	}
	const float Reservation = ManaReservationFor(Reserving);
	return ManaPoolBecomesHealth(Reserving)
		? Reserving->UnreservedMaximumHealth() > Reservation
		: Reserving->UnreservedMaximumMana() + KINDA_SMALL_NUMBER >= Reservation;
}

bool UCataclysmSelfBuffSkill::ReservesAsAnAura(const UAbilitySystemComponent* AbilitySystem) const
{
	// WHILE IT IS ON, WHATEVER THE ROWS SAY NOW, so a reprice keeps the hold it took; and with the row, before it is on.
	return bHeldAsAura || HeldAsAuraWithRows(AbilitySystem);
}

bool UCataclysmSelfBuffSkill::OnlySwitchesOn() const
{
	return HeldAsAuraWithRows(GetAbilitySystemComponentFromActorInfo());
}

float UCataclysmSelfBuffSkill::ManaCostInPlaceOfTheRows(const UAbilitySystemComponent* AbilitySystem) const
{
	// "NO COOLDOWN, RESERVING MANA WHILE IT IS ON": turning it on costs nothing, as an aura's switch-on costs nothing.
	return HeldAsAuraWithRows(AbilitySystem) ? 0.0f : -1.0f;
}

bool UCataclysmSelfBuffSkill::CheckCost(const FGameplayAbilitySpecHandle Handle,
										const FGameplayAbilityActorInfo* ActorInfo,
										FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}
	// AND ROOM FOR THE RESERVATION, for a buff a row holds as an aura that is not on yet, as `UCataclysmAuraSkill::CheckCost`
	// asks it. Every timed buff, and one already on, is not asked.
	const UAbilitySystemComponent* Theirs = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return bHeldAsAura || !HeldAsAuraWithRows(Theirs) || HasRoomToHoldAsAnAura(Theirs);
}

void UCataclysmSelfBuffSkill::RetakeTheBurningCount()
{
	if (!bHeldAsAura || !Avatar())
	{
		return;
	}
	// TAKEN AGAIN AND PUT BACK, as `SecondPassed` puts its bonus back: a stat modifier is held by a handle and has no route
	// to change its value in place. The timed buff's count is fixed at the cast by its sentence ("currently burning");
	// an aura has no cast to fix it at, so it follows the fire, a judgement of the proposal.
	CountTheEnemiesAround();
	RevokeIncrease();
	GrantIncrease();
}

void UCataclysmSelfBuffSkill::CountTheEnemiesAround()
{
	BurningEnemiesAtCast = 0;
	PinnedEnemiesAtCast = 0;
	BleedingEnemiesAtCast = 0;
	AActor* Self = Avatar();
	// MEASURED FROM WHERE THE USE IS CAST, which is the caster's own place unless a free start was given another: a
	// support skill gadget's, ruled 2026-10-16 (S13), so Burning Wrath and Held Fast count around the gadget.
	if (Self && ScaledRadiusCm() > 0.0f)
	{
		const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
		// AND THE BLEED, by the tag its own ailment row grants (W10).
		const FCataclysmAilmentKind* BleedKind = UCataclysmAilments::KindNamedInASkillRow(TEXT("Bleed"));
		const FGameplayTag Bleed = BleedKind
			? FGameplayTag::RequestGameplayTag(FName(BleedKind->TagName), /*ErrorIfNotFound=*/false)
			: FGameplayTag();
		for (AActor* Nearby : UCataclysmTargeting::FindEnemiesInSphere(
				GetWorld(), Self, CastOrigin(), ScaledRadiusCm()))
		{
			if (UCataclysmSkillEffects::HasTag(Nearby, Burn))
			{
				++BurningEnemiesAtCast;
			}

			if (Bleed.IsValid() && UCataclysmSkillEffects::HasTag(Nearby, Bleed))
			{
				++BleedingEnemiesAtCast;
			}

			if (UCataclysmSkillEffects::IsPinned(Nearby))
			{
				++PinnedEnemiesAtCast;
			}
		}
	}
}

void UCataclysmSelfBuffSkill::RepeatTick()
{
	++Repeats;
	LastRepeatLit = 0;
	LastRepeatShoved = 0;

	AActor* Self = Avatar();
	const bool bDoesSomething = Params.bBurns || Params.KnockbackCm > 0.0f;
	if (!Self || !bDoesSomething || ScaledRadiusCm() <= 0.0f)
	{
		// A buff that states an interval and nothing to do on it ticks and
		// changes nothing. That is the honest answer for a row that asked to
		// repeat without saying what repeats, and it costs one test.
		return;
	}

	// WHICH ENEMIES, AND THE ROW ALREADY HAS A WORD FOR IT. Held Fast says "any
	// PINNED enemy within 12 meters", and its `ScalingSource=Pinned` is that
	// word. Reusing it means the count that feeds the damage bonus and the set
	// that gets relit cannot disagree; a second parameter meaning the same thing
	// could.
	const bool bOnlyPinned =
		UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Pinned"));

	// AROUND WHERE THE USE WAS CAST, the caster's own place unless a free start was given another: a support skill
	// gadget's, ruled 2026-10-16 (S13), so Coil of Embers and Held Fast pulse around the gadget.
	for (AActor* Nearby : UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, CastOrigin(), ScaledRadiusCm()))
	{
		if (bOnlyPinned)
		{
			if (!UCataclysmSkillEffects::IsPinned(Nearby))
			{
				continue;
			}
			ShowOnThePinned(*Nearby);
		}

		// A DESIGNED BURN, because the row states `Burn` and this is its own
		// sentence rather than a chance on hit. Issue #917: without that
		// decision a Support-slot buff could not set anything alight at all,
		// because its damage is zero by design and this passes zero.
		//
		// ZERO IS PASSED AS THE HIT, AND IT IS THE TRUTH. Nothing was struck --
		// the fire is the buff's, not a blow's -- and burn has been a flat 25 a
		// second since 2026-08-24, so the figure changes nothing about what the
		// burn deals.
		if (Params.bBurns
			&& UCataclysmSkillEffects::ApplyBurn(Self, Nearby, /*HitDamage=*/0.0f,
												 /*bScalesWithInstigator=*/true,
												 /*bBurnIsDesigned=*/true,
												 /*DealtBy=*/nullptr, /*Skill=*/this))
		{
			++LastRepeatLit;
		}

		// AND A ROW MAY SHOVE ON THE SAME REPEAT. The Whip's Coil of Embers:
		// "any enemy that comes within 3 meters is hauled off their feet and
		// dragged back out to the edge of your reach."
		//
		// THE SWEEP IS WHAT MAKES IT "ANY ENEMY THAT COMES WITHIN". There is no
		// blow to hang it on: the coil is a Support-slot buff that never strikes
		// anything, so the knockback rider in `HitTargets` -- which is where
		// every other shove in the game happens -- can never fire for it. A
		// repeat that looks at the radius is the only shape that expresses a
		// condition about approaching rather than about being hit.
		//
		// "OFF THEIR FEET" IS NOT A KNOCKDOWN AND THE ROW SAYS SO BY OMISSION.
		// The Whip's own Gathering states `ForcedMovement=Pull, Knockdown` when
		// it means a creature cannot rise; this row states `Knockback` and
		// nothing else, so what it describes is the shove.
		//
		// AWAY FROM THE PLACE IT WAS CAST, when a free start was given one: a support skill gadget's (S13).
		const FVector ThrownFrom = Nearby->GetActorLocation();
		if (Params.KnockbackCm > 0.0f
			&& (bFreeRepeatHasOrigin
					? UCataclysmSkillEffects::ApplyKnockbackFrom(Self, Nearby, FreeRepeatOrigin,
																 Params.KnockbackCm)
					: UCataclysmSkillEffects::ApplyKnockback(Self, Nearby,
															 Params.KnockbackCm)))
		{
			++LastRepeatShoved;
			if (LastRepeatShoved <= CataclysmSkillVisualRows::StruckAtOnce)
			{
				DrawItsOwnEffects(ECataclysmVisualMoment::ThrownOut, CastOrigin(), ThrownFrom, Nearby);
			}
		}
	}

	if (LastRepeatLit > 0 || LastRepeatShoved > 0)
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' set %d %senemies alight and shoved %d on repeat %d."),
			*SkillName, LastRepeatLit, bOnlyPinned ? TEXT("pinned ") : TEXT(""),
			LastRepeatShoved, Repeats);
	}
}

void UCataclysmSelfBuffSkill::NoteBlowTaken(AActor* Striker, bool bWasMelee,
											bool bWasDamageOverTime,
											float DealtToHealth)
{
	// THE STORE FILLS FIRST AND IS A SEPARATE SENTENCE FROM SETTING ATTACKERS
	// ALIGHT. Martyr's Ember: "40% of all damage you take while it lasts is
	// stored." Two rows react to a blow taken and they react to different halves
	// of it, so neither may return early past the other. Issue #1162.
	//
	// EVERY BLOW, INCLUDING ONE OVER TIME AND ONE FROM A DISTANCE. The row says
	// "all damage you take" with no qualification, unlike Burning Wrath's
	// "strikes you in MELEE" below, which is why the two arguments are read
	// there and not here.
	//
	// OF WHAT REACHED HEALTH, which is the figure the dispatcher carries and the
	// same one the design defines leech against. A share of what was SENT would
	// fill the store from a blow that armour stopped completely.
	if (Params.StoresFromHitTaken > 0.0f && DealtToHealth > 0.0f)
	{
		const float Ceiling = StoreCeiling();
		if (Ceiling > 0.0f)
		{
			const float Added = DealtToHealth * Params.StoresFromHitTaken / 100.0f;
			Stored = FMath::Min(Stored + Added, Ceiling);
			ShowHowFullItIs();
		}
		else
		{
			// A STORE WITH NO CEILING IS REFUSED RATHER THAN LEFT UNBOUNDED. The
			// row states "capped at 200% weapon damage", and a store that grew
			// for as long as its holder could survive being hit is the one
			// outcome the cap exists to prevent. The generator writes the cap on
			// every row that states a store, so reaching here means the imported
			// table is older than the sheet.
			UE_LOG(LogCataclysm, Warning,
				TEXT("'%s' stores a share of the damage its holder takes and "
					 "states no StoreCapPercent, so nothing was stored. Run "
					 "tools/generate_datatable_assets.py."),
				*SkillName);
		}
	}

	if (!Params.bBurnsAttackers)
	{
		// Every self buff in the game but Burning Wrath. It costs one test.
		return;
	}

	// "ANY ENEMY THAT STRIKES YOU IN MELEE", AND BOTH HALVES OF THAT ARE
	// REFUSALS. An arrow or a spell is a blow taken and is not a strike in melee;
	// a burn already on the holder is not a strike at all. The dispatcher is told
	// about all of them and this is where the row's own wording narrows it.
	if (!bWasMelee || bWasDamageOverTime || !IsValid(Striker))
	{
		return;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}

	// A DESIGNED BURN, because the row states it and this is its own sentence
	// rather than a chance on hit. Issue #917: without that decision a
	// Support-slot buff could not set anything alight, because its damage is zero
	// by design and this passes zero.
	//
	// ZERO IS PASSED AS THE HIT, AND IT IS THE TRUTH. The holder struck nobody --
	// it was struck -- and burn has been a flat 25 a second since 2026-08-24, so
	// the figure changes nothing about what the burn deals.
	//
	// THE HOLDER IS CREDITED WITH IT rather than the striker, so the burn is the
	// player's damage, scales with the player's three damage over time stats, and
	// is what a Masochist's own nodes can read.
	if (UCataclysmSkillEffects::ApplyBurn(Self, Striker, /*HitDamage=*/0.0f,
										  /*bScalesWithInstigator=*/true,
										  /*bBurnIsDesigned=*/true,
										  /*DealtBy=*/nullptr, /*Skill=*/this))
	{
		++AttackersLit;

		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' set '%s' alight for striking its holder."),
			*SkillName, *Striker->GetName());
	}
}

float UCataclysmSelfBuffSkill::StoreCeiling() const
{
	if (Params.StoreCapPercent <= 0.0f)
	{
		return 0.0f;
	}

	const float WeaponDamage = UCataclysmSkillEffects::WeaponDamageOf(
		UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return WeaponDamage * Params.StoreCapPercent / 100.0f;
}

void UCataclysmSelfBuffSkill::NoteBlowLandedInUse(AActor* Target, const FVector& Where, bool bFromBehind,
												  bool bCritical, const UGameplayAbility* BySkill, int32 ByUse)
{
	TGuardValue<const UGameplayAbility*> BySkillNow(SpendingSkillNow, BySkill);
	TGuardValue<int32> ByUseNow(SpendingUseNow, ByUse);
	NoteBlowLanded(Target, Where, bFromBehind, bCritical);
}

const TCHAR* UCataclysmSelfBuffSkill::StoreSpendStrikesNearestOtherMetresStat =
	TEXT("store_spend_strikes_nearest_other_metres");

float UCataclysmSelfBuffSkill::SpendStrikesNearestOtherCmWithRows() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names Martyr's Ember's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(StoreSpendStrikesNearestOtherMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffMeleeHitsChainMetresStat = TEXT("buff_melee_hits_chain_metres");

float UCataclysmSelfBuffSkill::MeleeHitsChainCmWithRows() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names Unchained Fury's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffMeleeHitsChainMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

AActor* UCataclysmSelfBuffSkill::ChainAMeleeHit(const UAbilitySystemComponent* Source, AActor* Struck, float HitAsDealt,
												const UCataclysmSkillTemplate* Delivering,
												const FCataclysmHitDelivery* AsTheFollowersOwn)
{
	const UCataclysmAbilitySystemComponent* Holder = Cast<const UCataclysmAbilitySystemComponent>(Source);
	if (!Holder || HitAsDealt <= 0.0f || !IsValid(Struck))
	{
		return nullptr;
	}
	// THE RUNNING SELF BUFF WITH THE LARGEST REACH, so two buffs worn together chain a hit once and not twice.
	UCataclysmSelfBuffSkill* Chaining = nullptr;
	float ReachCm = 0.0f;
	for (const FGameplayAbilitySpec& Spec : Holder->GetActivatableAbilities())
	{
		UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance());
		if (!Buff || !Spec.IsActive())
		{
			continue;
		}
		if (Buff->bChainingAHit)
		{
			// A HIT REACHED FROM INSIDE A CHAINED HIT NEVER CHAINS.
			return nullptr;
		}
		const float Cm = Buff->MeleeHitsChainCmWithRows();
		if (Cm > ReachCm)
		{
			ReachCm = Cm;
			Chaining = Buff;
		}
	}
	return Chaining ? Chaining->ChainTheHit(Struck, HitAsDealt, ReachCm, Delivering, AsTheFollowersOwn) : nullptr;
}

AActor* UCataclysmSelfBuffSkill::ChainTheHit(AActor* Struck, float HitAsDealt, float ReachCm,
											 const UCataclysmSkillTemplate* Delivering,
											 const FCataclysmHitDelivery* AsTheFollowersOwn)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (bChainingAHit || !Self || !World || !IsValid(Struck) || HitAsDealt <= 0.0f || ReachCm <= 0.0f)
	{
		return nullptr;
	}
	TGuardValue<bool> Chaining(bChainingAHit, true);

	// THE NEAREST OTHER LIVING ENEMY WITHIN REACH OF THE STRUCK ONE, skipping every enemy the same blow struck unless the
	// delivering skill can shotgun (this buff's own answer for a blow of no known skill), as Martyr's Ember's echo does.
	const bool bShotguns = Delivering ? Delivering->CanShotgun() : CanShotgun();
	const TArray<AActor*>* Together = Delivering ? Delivering->TargetsBeingStruck : nullptr;
	const FVector From = Struck->GetActorLocation();
	AActor* Nearest = nullptr;
	double NearestSquared = TNumericLimits<double>::Max();
	for (AActor* Other : UCataclysmTargeting::FindEnemiesInSphere(World, Self, From, ReachCm))
	{
		if (Other == Struck || !IsValid(Other) || UCataclysmSkillEffects::IsDead(Other))
		{
			continue;
		}
		if (!bShotguns && Together && Together->Contains(Other))
		{
			continue;
		}
		const double Squared = FVector::DistSquared(Other->GetActorLocation(), From);
		if (Squared < NearestSquared)
		{
			NearestSquared = Squared;
			Nearest = Other;
		}
	}
	if (!Nearest)
	{
		return nullptr;
	}

	// HALF THE HIT AS IT WAS SENT, BY THE DIRECT ROUTE. OF THE WEARER'S OWN HIT, credited to this buff as Martyr's Ember's
	// echo is, with the wearer's critical strike chance, penetration and leech; and its weapon's own bonus once, as the hit
	// had it, because the figure halved is the one sent, before that bonus.
	const float Amount = HitAsDealt * ChainedHitPercent / 100.0f;
	FCataclysmHitDelivery Delivery;
	Delivery.Skill = this;
	AActor* Dealer = Self;
	// OF A FOLLOWER'S HIT, DEALT BY THE FOLLOWER, as the repeat the Chorus has a minion make is (`UCataclysmChorus`): see
	// `ChainAMeleeHit`'s `AsTheFollowersOwn`. The struck enemy pays the follower its commander's leech as for any blow of
	// its own (`UCataclysmLeech::NoteMinionHit`). Until 2026-12-21 the wearer dealt it: half of a taken enemy's 100 landed
	// 55, by the 10% of the wearer's Slashing weapon, which is "applied once, to the blow the weapon dealt" (2026-12-05).
	if (AsTheFollowersOwn)
	{
		Delivery = *AsTheFollowersOwn;
		Delivery.BlowName = FName(*SkillName);
		Dealer = AsTheFollowersOwn->DealtBy.Get();
	}
	FCataclysmDamageResult Landed;
	if (!IsValid(Dealer) || !UCataclysmSkillEffects::ApplyDirectDamage(Dealer, Nearest, Amount, Delivery, &Landed))
	{
		return nullptr;
	}
	// AND A FOLLOWER'S AILMENT ROLL, the wearer's chances and its minions', which the wearer's own half carries on the blow.
	if (AsTheFollowersOwn)
	{
		const ACataclysmMinion* AsMinion = Cast<ACataclysmMinion>(Dealer);
		UCataclysmAilments::RollForAFollowersBlow(
			Dealer, Nearest, Landed.Landed(), Landed.DealtToHealth, Landed.bWasCritical,
			Landed.bEvaded || Landed.bRefusedByImmunityToAttacker, UCataclysmCommand::CommanderOf(Dealer),
			AsMinion ? AsMinion->TypeTags : UCataclysmCommand::ThrallMinionTags(), /*bArea=*/false,
			/*LevelFactor=*/1.0f, AsMinion ? AsMinion->SummoningSkillRow : NAME_None,
			/*bAddChancesSetOnTheDefender=*/true, /*bOnlyUnderConduit=*/true);
	}
	++HitsChained;
	LastChainedAmount = Amount;
	LastChainedOnto = Nearest;
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' chained a hit of %.1f from '%s' onto '%s' for %.1f."), *SkillName,
		   HitAsDealt, *GetNameSafe(Struck), *GetNameSafe(Nearest), Amount);
	return Nearest;
}

void UCataclysmSelfBuffSkill::EchoTheSpend(AActor* Struck, float Amount)
{
	const float ReachCm = SpendStrikesNearestOtherCmWithRows();
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (ReachCm <= 0.0f || Amount <= 0.0f || !Self || !World || !IsValid(Struck))
	{
		return;
	}

	// A NEW USE OF THE SPENDING SKILL STARTS ITS RECORD AFRESH. A blow of no known use is a use of its own.
	if (SpendingUseNow <= 0 || EchoUseNumber != SpendingUseNow || EchoUseSkill.Get() != SpendingSkillNow)
	{
		StruckInEchoUse.Reset();
		EchoUseSkill = SpendingSkillNow;
		EchoUseNumber = SpendingUseNow;
	}

	// WHAT THE USE HAS STRUCK DIRECTLY: this enemy, and every enemy its blow strikes together with it.
	StruckInEchoUse.AddUnique(Struck);
	const UCataclysmSkillTemplate* Spending = Cast<const UCataclysmSkillTemplate>(SpendingSkillNow);
	if (Spending && Spending->TargetsBeingStruck)
	{
		for (AActor* Together : *Spending->TargetsBeingStruck)
		{
			StruckInEchoUse.AddUnique(Together);
		}
	}

	// UNLESS THE SPENDING SKILL CAN SHOTGUN (this buff's own answer for a blow of no known skill), the nearest living
	// enemy within reach of the struck one that the use has not struck.
	const bool bShotguns = Spending ? Spending->CanShotgun() : CanShotgun();
	AActor* Nearest = nullptr;
	for (AActor* Other : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Struck->GetActorLocation(), ReachCm))
	{
		if (Other == Struck || !IsValid(Other) || UCataclysmSkillEffects::IsDead(Other))
		{
			continue;
		}
		if (!bShotguns && StruckInEchoUse.Contains(Other))
		{
			continue;
		}
		Nearest = Other;
		break;
	}
	if (!Nearest)
	{
		return;
	}

	// THE SAME ROUTE AND AMOUNT AS THE SPEND, which never reaches the spend again.
	FCataclysmHitDelivery Delivery;
	Delivery.Skill = this;
	if (UCataclysmSkillEffects::ApplyDirectDamage(Self, Nearest, Amount, Delivery))
	{
		StruckInEchoUse.AddUnique(Nearest);
		// A TONGUE OF FIRE JUMPS FROM THE ONE STRUCK TO THE OTHER.
		DrawItsOwnEffects(ECataclysmVisualMoment::Step, Struck->GetActorLocation(), Nearest->GetActorLocation(), Nearest);
		++SpendsEchoed;
		LastEchoAmount = Amount;
		LastEchoedOnto = Nearest;
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' echoed %.1f of its spend onto '%s'."), *SkillName, Amount,
			   *GetNameSafe(Nearest));
	}
}

float UCataclysmSelfBuffSkill::StoreSpendPerBlow() const
{
	if (Params.StoreSpentPerHit <= 0.0f)
	{
		return 0.0f;
	}

	const float WeaponDamage = UCataclysmSkillEffects::WeaponDamageOf(
		UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return WeaponDamage * Params.StoreSpentPerHit / 100.0f;
}

void UCataclysmSelfBuffSkill::NoteBlowLanded(AActor* Target,
											const FVector& Where,
											bool bFromBehind,
											bool bCritical)
{
	// THE STORE PAYS OUT FIRST, AND IT IS A SEPARATE SENTENCE FROM THE TWO
	// BELOW. Martyr's Ember: "each hit you land spends part of the store as
	// bonus fire damage until it is empty." Issue #1162.
	//
	// ONCE PER ENEMY HIT, BECAUSE THIS FUNCTION IS CALLED ONCE PER ENEMY HIT.
	// `UCataclysmSkillTemplate::HitTargets` walks its targets and calls the
	// dispatcher inside that loop, so a blow catching four enemies lands four
	// hits and gives every one of them the bonus. That follows from the row's own
	// words -- "each hit you land" -- and it means a wide skill empties the store
	// faster than a single-target one. The parameter's own header says so, since
	// it is the largest thing to know before tuning the number.
	//
	// AS AN ABSOLUTE AMOUNT RATHER THAN AS A PERCENT OF WEAPON DAMAGE, so the
	// caster's own increases are not applied to it a second time. The store was
	// filled from damage that had already been through the pipeline once, and
	// `StoreSpentPerHit` has already been turned into damage by
	// `StoreSpendPerBlow`.
	//
	// IT CANNOT SET OFF ANOTHER ROUND OF THIS. `ApplyDirectDamage` is not the
	// path that calls the dispatcher -- `HitTargets` and the three routes issue
	// #1938 added are -- so a bonus landing on
	// a target cannot spend the store again.
	if (Stored > 0.0f && IsValid(Target))
	{
		const float Spend = FMath::Min(StoreSpendPerBlow(), Stored);
		if (Spend > 0.0f)
		{
			AActor* Self = Avatar();
			FCataclysmHitDelivery Delivery;
			Delivery.Skill = this;
			if (Self && UCataclysmSkillEffects::ApplyDirectDamage(
					Self, Target, Spend, Delivery))
			{
				Stored -= Spend;
				StoreSpent += Spend;
				ShowHowFullItIs();
				if (DrawsItsOwnEffects())
				{
					const float Ceiling = StoreCeiling();
					FCataclysmSkillVisuals::PlaySpent(*Self, *Target, LooksAs(), TypeItsEffectsAreDrawnAs(), Ceiling > 0.0f ? Spend / Ceiling : 1.0f);
				}

				UE_LOG(LogCataclysm, Verbose,
					TEXT("'%s' spent %.1f of its store on '%s', leaving %.1f."),
					*SkillName, Spend, *Target->GetName(), Stored);

				// AND THE SAME AMOUNT ON THE NEAREST OTHER ENEMY, WHEN A ROW SAYS SO (Martyr's Ember's skill enchantment,
				// DEM-FST-P-3, 2026-12-19), once per enemy per use of the spending skill.
				EchoTheSpend(Target, Spend);
			}
		}
	}

	// THE DAGGER'S SLIPSTREAM: "every enemy you strike from behind returns your
	// movement skill to you at once. Blows landed from the front do nothing for
	// it." The second sentence is why this is a test and not an unconditional
	// refund, and it is the only reason the side travels this far.
	//
	// `Requires=RearHit` IS WHAT ASKS. Every other condition that key may name is
	// judged before the cast in `RequirementsAreMet`, which deliberately leaves
	// this one out; this is the other end of that decision finally being read.
	//
	// AT ONCE AND EVERY TIME, WITH NO LIMIT, which is what the row says. What
	// bounds it is that returning a cooldown already returned does nothing:
	// `RefundCooldown` answers false when there was no cooldown effect to take
	// off, so a second rear blow while the movement skill is already ready is
	// counted as nothing rather than banked.
	//
	// THE FLARE IS DRAWN AT EVERY SUCH BLOW, whether or not it had a cooldown to give back: "flares up with every blow
	// from behind", the owner's approved line, 2026-12-22.
	if (bFromBehind && RequiresCondition(TEXT("RearHit")))
	{
		CooldownsReturned += RefundCooldown() ? 1 : 0;
		if (const AActor* Holder = Avatar())
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Hit, Holder->GetActorLocation(), Holder->GetActorLocation(), Holder);
		}
	}

	// AND ONCE FOR EACH ATTACK THAT LANDS, for a buff that asks for no kind of blow and has a look for it (War's Combat Stance, 2026-12-23):
	// an attack on five enemies tells this five times.
	if (const AActor* const Holder = Avatar(); Holder && !RequiresCondition(TEXT("RearHit"))
		&& (!SpendingSkillNow || AttackShownOf != SpendingSkillNow || AttackShownInUse != SpendingUseNow))
	{
		AttackShownOf = SpendingSkillNow;
		AttackShownInUse = SpendingUseNow;
		DrawItsOwnEffects(ECataclysmVisualMoment::Hit, Holder->GetActorLocation(), Holder->GetActorLocation(), Holder);
	}

	// AND A ROW LAYING ITS RIDERS WITH EVERY BLOW LAYS THEM ON WHAT THIS ONE HIT. Issue #2885, the Death draft's N17,
	// slice DS4: the Fist's Hemlock, "every blow you land while it lasts Poisons what it hits"; the Whip's Death Grip,
	// "every blow you land drags what it hits 1 meter toward you. Each drag within 5 seconds of the last on the same
	// enemy goes half as far"; and the Spear's Grim Reach, "every hit you land Cripples what it hits". Groundbreaker's
	// verb, with the buff's own riders in the order a strike lays its own: the stated ailment (`ApplyStatedAilmentTo`),
	// the forced movement (`ApplyForcedMovementTo`, whose pull is halved within five seconds on the same target by the
	// displacement rule every pull meets, so Death Grip's second sentence is that rule and needs no key), then the named
	// effects (`ApplyNamedEffectsTo`). ON WHAT THE BLOW HIT AND NOT ON THE HOLDER, which `ActivateAbility` therefore
	// grants no effect to. NOT ON A BLOW THAT KILLED, a judgement: a body is neither poisoned nor dragged.
	//
	// NOT WHILE THE BUFF IS SET ON AN ENEMY (Hemlock, DTH-FST-P-3): the enemy holds it instead of the holder, and the
	// blows that land on that enemy roll its ailment through `UCataclysmAilments::AddChancesSetOn`.
	//
	// A ROW THAT DRAWS THE NEIGHBOURS OF WHAT WAS STRUCK LEAVES THE ENEMY STRUCK WHERE IT IS, and draws them whether or
	// not the blow killed it: the Void Warhammer's Weight, 2026-12-21. See `PullTheNeighboursOf`.
	const bool bPullsNeighbours = Params.PullsNeighboursWithinCm > 0.0f;
	if (Params.bEveryBlow && bPullsNeighbours && !SetOnEnemyThisCast.IsValid())
	{
		PullTheNeighboursOf(Target, Where);
	}
	if (Params.bEveryBlow && IsValid(Target) && !SetOnEnemyThisCast.IsValid())
	{
		AActor* Holder = Avatar();
		if (Holder && Holder != Target && !UCataclysmSkillEffects::IsDead(Target) && !AtNoHealth(Target))
		{
			ApplyStatedAilmentTo(Holder, Target, /*DealtToHealth=*/-1.0f, bCritical);
			ApplyStatedHitMarksTo(Holder, Target);
			// A ROW THAT THROWS INSTEAD OF DRAGGING (Death Grip, DTH-WHP-P-6) knocks the enemy back from the holder in
			// place of the pull, and strikes it once if something solid stops it short; the buff's holds are laid as
			// before. Only for a buff whose blows pull or drag, which is what "instead" replaces.
			const float ThrowCm = ThrowsInsteadOfDragCmWithRows();
			const FString Verbs = ParamsNow().ForcedMovement;
			const bool bDrags = UCataclysmShapeParamRows::ListHolds(Verbs, TEXT("Pull"))
				|| UCataclysmShapeParamRows::ListHolds(Verbs, TEXT("Drag"));
			if (ThrowCm > 0.0f && bDrags)
			{
				bool bStoppedShort = false;
				UCataclysmSkillEffects::ApplyKnockback(Holder, Target, ThrowCm, &bStoppedShort);
				ApplyForcedMovementTo(Holder, Target, /*DamageDealt=*/0.0f, /*bDisplacementsReplaced=*/true);
				if (bStoppedShort)
				{
					TGuardValue<float> Impact(Params.WallImpactPercent, ThrownIntoWallPercentWithRows());
					StrikeTheWallImpact(Holder, Target);
				}
				++ThrowsMade;
			}
			else
			{
				ApplyForcedMovementTo(Holder, Target, /*DamageDealt=*/0.0f,
									  /*bDisplacementsReplaced=*/bPullsNeighbours);
			}
			ApplyNamedEffectsTo(Target);
			++BlowsLaidOn;
		}
	}

	// AND WHOEVER STANDS NEAR IS THROWN AWAY, WHEN A ROW SAYS SO (Long Dark, 2026-12-23), whatever the buff's own row does.
	if (const float NearCm = FromWornRows(BuffBlowsThrowTheNearWithinMetresStat) * 100.0f;
		NearCm > 0.0f && IsValid(Target) && !SetOnEnemyThisCast.IsValid())
	{
		AActor* Holder = Avatar();
		if (Holder && Holder != Target && !UCataclysmSkillEffects::IsDead(Target) && !AtNoHealth(Target)
			&& FVector::Dist2D(Holder->GetActorLocation(), Target->GetActorLocation()) <= NearCm)
		{
			UCataclysmSkillEffects::ApplyKnockback(Holder, Target, FromWornRows(BuffBlowsThrowTheNearMetresStat) * 100.0f);
		}
	}

	if (Params.Terrain.IsEmpty())
	{
		// Every self buff in the game but Groundbreaker. It costs a string test.
		return;
	}

	// BENEATH WHAT THE BLOW HIT, WHICH IS WHY THE POSITION IS PASSED IN.
	// Groundbreaker says "cracks the ground beneath what it hits", so a fissure
	// opens where the target stood and not under the character that swung. The
	// two are a weapon's reach apart, which for a Warhammer is three and a half
	// metres and is more than a fissure's own two metre radius.
	//
	// A CIRCLE, SO BOTH ENDS ARE THAT POINT. A wall is the only kind whose ends
	// differ and no self buff leaves one.
	//
	// UNLESS A ROW RUNS IT AS A CRACK IN THE DIRECTION OF THE BLOW: "Groundbreaker's fissures run as 5 meter cracks in the
	// direction of your blow instead of 2 meter patches" (DEM-HAM-P-3, accepted 2026-12-12). The direction is from the
	// holder to what it hit, along the floor; the holder's facing when the two stand on one spot. The near end is under
	// what the blow hit, so the crack's rounded near end reaches its own half-width behind it, and the far end is placed
	// so the crack is the row's length from end to end. `CrackWidthFraction` of the row's radius wide either side.
	const float CrackCm = CrackLengthCm();
	if (CrackCm > 0.0f)
	{
		const AActor* Swinger = Avatar();
		FVector Along = Swinger ? Where - Swinger->GetActorLocation() : FVector::ZeroVector;
		Along.Z = 0.0f;
		if (Along.IsNearlyZero() && Swinger)
		{
			Along = Swinger->GetActorForwardVector();
			Along.Z = 0.0f;
		}
		const FVector Way = Along.GetSafeNormal();
		const float HalfWidthCm = Params.TerrainSizeCm * AreaOfEffectMultiplier() * CrackWidthFraction;
		const float LineCm = FMath::Max(0.0f, CrackCm - 2.0f * HalfWidthCm);
		if (LeaveTerrainAlong(Where, Where + Way * LineCm, CrackWidthFraction))
		{
			++TerrainLeft;
		}
		return;
	}
	if (LeaveTerrainAlong(Where, Where))
	{
		++TerrainLeft;
	}
}

int32 UCataclysmSelfBuffSkill::PullTheNeighboursOf(const AActor* Struck, const FVector& Where)
{
	const int32 Pulled = DrawTheNeighboursTo(Avatar(), Struck, Where);
	NeighboursPulled += Pulled;
	return Pulled;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffBlowsThrowTheNearWithinMetresStat =
	TEXT("buff_blows_throw_the_near_within_metres");
const TCHAR* UCataclysmSelfBuffSkill::BuffBlowsThrowTheNearMetresStat = TEXT("buff_blows_throw_the_near_metres");

const TCHAR* UCataclysmSelfBuffSkill::TerrainCrackMetresStat = TEXT("terrain_crack_metres");

float UCataclysmSelfBuffSkill::CrackLengthCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as a strike's line is, so the row reaches Groundbreaker and no other skill.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(TerrainCrackMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

void UCataclysmSelfBuffSkill::CriticalStrikeLanded(AActor* Struck, const UGameplayAbility* BySkill)
{
	// A STRIKE OF THIS BUFF'S OWN CALLS NO OTHER, by its name or because this buff is striking now: "a crow's own
	// critical strike calls no other". And nothing for a buff not running, or stating no `StrikesOnCritical`.
	if (bSendingACrow || BySkill == this || !IsActive() || !Params.bStrikesOnCritical)
	{
		return;
	}

	AActor* Holder = Avatar();
	UWorld* World = GetWorld();
	if (!Holder || !World)
	{
		return;
	}

	// AT MOST ONE A QUARTER SECOND: "at most four crows dive each second". A critical strike inside it calls nothing.
	const double Now = World->GetTimeSeconds();
	if (LastCrowAt >= 0.0 && Now - LastCrowAt < static_cast<double>(CrowCooldownSeconds))
	{
		return;
	}

	// AT THE ENEMY STRUCK, OR, IF THE STRIKE KILLED IT, AT THE NEAREST WITHIN THE ROW'S OWN RADIUS OF WHERE IT STOOD: "or
	// at the nearest enemy within 10 meters if the strike killed it". The blow is wholly resolved by now, so dead or at no
	// health is the strike's kill. The row's own `Radius`, not widened by area of effect: it says whom the crow
	// picks.
	AActor* CrowAt = nullptr;
	if (IsValid(Struck))
	{
		if (!UCataclysmSkillEffects::IsDead(Struck) && !AtNoHealth(Struck))
		{
			CrowAt = Struck;
		}
		else if (Params.RadiusCm > 0.0f)
		{
			for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(World, Holder, Struck->GetActorLocation(),
																		 Params.RadiusCm))
			{
				if (Near != Struck && !AtNoHealth(Near))
				{
					CrowAt = Near;
					break;
				}
			}
		}
	}
	if (!CrowAt)
	{
		return;
	}

	// THE QUARTER SECOND IS CLAIMED BEFORE THE STRIKE, so nothing the strike sets off -- its own critical strike among it
	// -- finds the buff free in the same instant.
	LastCrowAt = Now;

	// AN ORDINARY HIT OF THE HOLDER'S, at the row's Damage Percent, with the skill's tags and its own critical strike
	// chance, naming this skill. See the header.
	FCataclysmHitDelivery CrowsDelivery;
	CrowsDelivery.CritChancePercent = CritChancePercent;
	CrowsDelivery.Skill = this;
	{
		TGuardValue<bool> Sending(bSendingACrow, true);
		UCataclysmSkillEffects::ApplyHit(Holder, CrowAt, GetDamagePercent(), SkillTags, CrowsDelivery);
	}
	++CrowsSent;

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' sent a strike at '%s' for a critical strike, %d this activation."),
		*SkillName, *GetNameSafe(CrowAt), CrowsSent);
}

void UCataclysmSelfBuffSkill::RevokeIncrease()
{
	if (IncreaseHandle == 0)
	{
		return;
	}

	if (UCataclysmAbilitySystemComponent* AbilitySystem =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Avatar())))
	{
		AbilitySystem->RemoveStatModifier(IncreaseHandle);
	}

	IncreaseHandle = 0;
	GrantedIncrease = 0.0f;
	GrantedScope = FGameplayTag();
}

const TCHAR* UCataclysmSelfBuffSkill::BuffLastsUntilYouMoveStat = TEXT("buff_lasts_until_you_move");

bool UCataclysmSelfBuffSkill::LastsUntilYouMove() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Fortify's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(BuffLastsUntilYouMoveStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmSelfBuffSkill::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
										   const FGameplayAbilityActorInfo* ActorInfo,
										   const FGameplayAbilityActivationInfo ActivationInfo) const
{
	// "NO COOLDOWN": a buff a row holds as an aura starts none, as an aura's slot has none (Burning Wrath's skill
	// enchantment, DEM-GAX-P-5). Asked first: such a buff never has its cooldown put off to its end either.
	if (HeldAsAuraWithRows(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr))
	{
		return;
	}

	// FORTIFY'S COOLDOWN STARTS WHEN IT ENDS (WAR-2HXB-P-4), however it ends: put off here, at the commit of a running
	// use that is not a free repeat, and started by `EndAbility`.
	if (!bStartingTheCooldownAtTheEnd && !bFreeRepeat && IsActive() && LastsUntilYouMove())
	{
		bCooldownWaitsForTheEnd = true;
		return;
	}
	Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo);
}

void UCataclysmSelfBuffSkill::EndWhenItsGadgetLetsGo()
{
	const ACataclysmMinion* const Gadget = Cast<ACataclysmMinion>(FreeRepeatCastBy.Get());
	if (IsActive() && (!Gadget || !Gadget->HoldsInItsAura(Avatar(), SkillRow)))
	{
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' ended: its gadget no longer holds its user."), *SkillName);
		Finish();
	}
}

void UCataclysmSelfBuffSkill::EndIfMoved()
{
	const AActor* Self = Avatar();
	if (!IsActive() || !bLastsUntilMovedThisUse || !Self)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(MovedCheckTimer);
		}
		return;
	}
	// WHATEVER MOVED IT, along the ground: a step, a movement skill, a shove or a pull (ruled 2026-12-19).
	const float MovedCm = static_cast<float>(FVector::Dist2D(Self->GetActorLocation(), StoodWhenItWentUp));
	if (MovedCm > MovedFarEnoughCm)
	{
		UE_LOG(LogCataclysm, Log, TEXT("'%s' ended: its caster moved %.0fcm."), *SkillName, MovedCm);
		Finish();
	}
}

void UCataclysmSelfBuffSkill::LayGrants()
{
	LiftGrants();
	if (Params.Grants.IsEmpty())
	{
		return;
	}

	UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	if (!AbilitySystem)
	{
		return;
	}

	// EVERY FIGURE FIRST, THEN EVERY LINE: laying a stat line runs the gear refresh, which writes the caster's whole stat
	// line again, so each figure is asked of the `buff_potency` the caster carried at the cast.
	//
	// RAISED BY THE CASTER'S `buff_potency`, the coordinating session's judgement (issue #2972), as `GrantIncrease`'s
	// More damage is. `MorePotent` hands back a figure of nought or less unchanged, so a figure below nought is raised by
	// its size and keeps its sign: `damage_taken:more:-20` under a `more` row of 20 is -24.
	//
	// THE SOURCE IS `SkillBuff`, as `GrantIncrease`'s is: authored, so it may grant a More multiplier.
	TArray<TPair<FName, FCataclysmStatModifier>> Laying;
	static const FName CannotWalkStat(UCataclysmSkillEffects::CannotWalkStat);
	for (const FCataclysmSkillGrant& Grant : Params.Grants)
	{
		// A USE THAT LASTS UNTIL ITS CASTER MOVES DOES NOT STOP IT MOVING (Fortify's skill enchantment, WAR-2HXB-P-4,
		// 2026-12-19): "no longer stops you moving". Every other entry is laid.
		if (bLastsUntilMovedThisUse && Grant.Stat == CannotWalkStat)
		{
			continue;
		}
		const float Size = MorePotent(Avatar(), SkillTags, FMath::Abs(Grant.Value));
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = Grant.Bucket;
		Modifier.Source = ECataclysmModifierSource::SkillBuff;
		Modifier.Value = Grant.Value < 0.0f ? -Size : Size;
		// AND THE ENTRY'S FOURTH PART, WHEN IT HAS ONE (the War weapon skills' slice WS4a, the WS4 plan's P2): the scale
		// and its step (Combat Stance's `per=block_chance`), the condition and its value (`when=`), and the one tag the
		// figure is scoped to (Fortify's `scope=Element.War`, Iron Skin's `scope=State.Staggered`). An entry of three
		// parts carries `Fixed`, `Always` and no tag, and lays what it laid before.
		Modifier.Scale = Grant.Scale;
		Modifier.ScaleStep = Grant.ScaleStep;
		Modifier.Condition = Grant.Condition;
		Modifier.ConditionValue = Grant.ConditionValue;
		if (Grant.Scope.IsValid())
		{
			Modifier.RequiredTags.AddTag(Grant.Scope);
		}
		Laying.Emplace(Grant.Stat, Modifier);
	}

	static const FName DamageStat(TEXT("damage"));
	for (const TPair<FName, FCataclysmStatModifier>& Grant : Laying)
	{
		// `damage` IS THE SKILL-SCOPED LIST'S, which names no stat and serves damage alone, where `GrantIncrease`'s More
		// damage goes. Scoped to nothing, so it raises all damage, as that one does -- unless the entry's `scope=` names a
		// tag (slice WS4a), when it raises only the blows of a skill carrying it.
		if (Grant.Key == DamageStat)
		{
			const int32 Handle = AbilitySystem->AddStatModifier(Grant.Value);
			if (Handle != 0)
			{
				GrantDamageHandles.Add(Handle);
			}
			continue;
		}
		const int32 Handle = AbilitySystem->AddSkillBuffStatLine(Grant.Key, Grant.Value);
		if (Handle != 0)
		{
			GrantLineHandles.Add(Handle);
		}
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' laid %d grant(s) for %.1fs."), *SkillName,
		GrantDamageHandles.Num() + GrantLineHandles.Num(), TotalDuration);
}

void UCataclysmSelfBuffSkill::LiftGrants()
{
	if (GrantDamageHandles.IsEmpty() && GrantLineHandles.IsEmpty())
	{
		return;
	}
	if (UCataclysmAbilitySystemComponent* AbilitySystem =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar())))
	{
		for (const int32 Handle : GrantDamageHandles)
		{
			AbilitySystem->RemoveStatModifier(Handle);
		}
		for (const int32 Handle : GrantLineHandles)
		{
			AbilitySystem->RemoveSkillBuffStatLine(Handle);
		}
	}
	GrantDamageHandles.Reset();
	GrantLineHandles.Reset();
}

bool UCataclysmSelfBuffSkill::TurnAStaggerIntoDamage(AActor* Target)
{
	UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target));
	if (!AbilitySystem)
	{
		return false;
	}

	// EVERY RUNNING SELF BUFF THAT STATES THE KEY, walked as `UCataclysmSkillTemplate::IsImmuneTo` walks running skills.
	// FIRST, WHETHER ANY OF THEM HAS ITS BONUS ON: then the stagger lands and nothing is refreshed (the ruling).
	UCataclysmSelfBuffSkill* Converting = nullptr;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance());
		if (!Buff || !Spec.IsActive() || Buff->Params.StaggerBecomesDamagePercent <= 0.0f
			|| Buff->Params.StaggerBecomesDamageSeconds <= 0.0f)
		{
			continue;
		}
		if (Buff->IsStaggerBonusRunning())
		{
			return false;
		}
		if (!Converting)
		{
			Converting = Buff;
		}
	}
	UWorld* World = Converting ? Converting->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}

	// INCREASED DAMAGE, RAISED BY `buff_potency` AS A GRANT IS, through the skill-scoped list `Grants`' damage joins.
	FCataclysmStatModifier Bonus;
	Bonus.Bucket = ECataclysmStatBucket::Increased;
	Bonus.Source = ECataclysmModifierSource::SkillBuff;
	Bonus.Value = MorePotent(Target, Converting->SkillTags, Converting->Params.StaggerBecomesDamagePercent);
	const int32 Handle = AbilitySystem->AddStatModifier(Bonus);
	if (Handle == 0)
	{
		return false;
	}
	Converting->StaggerBonusHandle = Handle;
	Converting->StaggerBonusHolder = AbilitySystem;
	++Converting->StaggersTurnedIntoDamage;
	World->GetTimerManager().SetTimer(Converting->StaggerBonusTimer,
		FTimerDelegate::CreateUObject(Converting, &UCataclysmSelfBuffSkill::EndStaggerBonus),
		Converting->Params.StaggerBecomesDamageSeconds, /*InbLoop=*/false);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' turned a stagger into %.1f%% increased damage for %.1fs."),
		*Converting->SkillName, Bonus.Value, Converting->Params.StaggerBecomesDamageSeconds);

	// AND THE STAGGER TURNED RELEASES A SHOCKWAVE, for a row of `BuffStaggerShockwaveMetresStat` (Iron Skin's skill
	// enchantment, WAR-FST-P-1, 2026-12-19): every living enemy within its reach of the wearer is staggered, through the
	// one path every stagger takes. After the walk of the running buffs above, so a stagger it lays cannot change that list
	// while it is walked.
	if (const float ShockCm = Converting->StaggerShockwaveCm(); ShockCm > 0.0f)
	{
		++Converting->StaggerShockwavesReleased;
		for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Target, Target->GetActorLocation(), ShockCm))
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy)
				&& UCataclysmSkillEffects::ApplyStagger(Target, Enemy, StaggerShockwaveSeconds))
			{
				++Converting->EnemiesStaggeredByShockwaves;
			}
		}
		UE_LOG(LogCataclysm, Log, TEXT("'%s' released a %.0fcm shockwave; %d enemies staggered in all."),
			   *Converting->SkillName, ShockCm, Converting->EnemiesStaggeredByShockwaves);
	}
	return true;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffStaggerShockwaveMetresStat = TEXT("buff_stagger_shockwave_metres");

float UCataclysmSelfBuffSkill::StaggerShockwaveCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Iron Skin's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FCataclysmRowAreas::GrownCm(FName(BuffStaggerShockwaveMetresStat),
			FMath::Max(0.0f, Mine->StatForSkill(FName(BuffStaggerShockwaveMetresStat), SkillTags, 0.0f)) * 100.0f, *this)
		: 0.0f;
}

void UCataclysmSelfBuffSkill::EndStaggerBonus()
{
	if (StaggerBonusHandle == 0)
	{
		return;
	}
	if (UCataclysmAbilitySystemComponent* Holder = Cast<UCataclysmAbilitySystemComponent>(StaggerBonusHolder.Get()))
	{
		Holder->RemoveStatModifier(StaggerBonusHandle);
	}
	StaggerBonusHandle = 0;
	StaggerBonusHolder.Reset();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StaggerBonusTimer);
	}
}

const TCHAR* UCataclysmSelfBuffSkill::BuffStoreSpreadOverHitsStat = TEXT("buff_store_spread_over_hits");

int32 UCataclysmSelfBuffSkill::StoreSpreadOverHits() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Braced Guard's tag set. NEVER BELOW ONE: one is paid whole.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const float Hits = Mine ? Mine->StatForSkill(FName(BuffStoreSpreadOverHitsStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(1, FMath::RoundToInt(Hits));
}

void UCataclysmSelfBuffSkill::NoteBlockedByHolder(UCataclysmAbilitySystemComponent* Holder, const AActor* Attacker,
												  float DamageBlocked)
{
	if (!Holder || DamageBlocked <= 0.0f)
	{
		return;
	}
	// THE RUNNING BUFFS GATHERED FIRST AND ACTED ON AFTER, so a reflected blow -- which may kill, and a kill may grant or
	// end abilities -- never changes the list being walked.
	TArray<UCataclysmSelfBuffSkill*> Running;
	for (const FGameplayAbilitySpec& Spec : Holder->GetActivatableAbilities())
	{
		UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance());
		if (Buff && Spec.IsActive() && (Buff->Params.bStoresBlockedDamage || Buff->Params.ReflectsBlockedPercent > 0.0f))
		{
			Running.Add(Buff);
		}
	}
	for (UCataclysmSelfBuffSkill* Buff : Running)
	{
		if (!IsValid(Buff))
		{
			continue;
		}

		if (const AActor* const Guarding = Buff->Avatar())
		{
			const FVector Stands = Guarding->GetActorLocation();
			Buff->DrawItsOwnEffects(ECataclysmVisualMoment::Blocked, Stands,
									IsValid(Attacker) ? Attacker->GetActorLocation() : Stands + Guarding->GetActorForwardVector() * 100.0, Guarding);
		}

		// BRACED GUARD: "Damage blocked during this time is stored and added to your next attack as bonus damage up to a
		// cap of 200% weapon damage". The cap measured now, as the store fills, by the buff's own `StoreCeiling`.
		if (Buff->Params.bStoresBlockedDamage)
		{
			Holder->StoreBlockedDamageForNextAttack(DamageBlocked, Buff->StoreCeiling(), Buff->StoreSpreadOverHits(), Buff->LooksAs(),
													Buff->TypeItsEffectsAreDrawnAs());
		}

		// FORTRESS: "every blocked hit is reflected back at the attacker for 500% of the blocked damage". The delivery of
		// the worn row that reflects a share of a blocked blow (`UCataclysmAbilitySystemComponent::ActOnEvent`'s
		// `bReflectBlocked`), so the two reflections of a block are the same kind of blow.
		AActor* Self = Buff->Avatar();
		AActor* Returned = const_cast<AActor*>(Attacker);
		if (Buff->Params.ReflectsBlockedPercent > 0.0f && Self && IsValid(Returned) && Returned != Self
			&& !UCataclysmSkillEffects::IsDead(Returned))
		{
			const float Reflected = DamageBlocked * Buff->Params.ReflectsBlockedPercent / 100.0f;
			FCataclysmHitDelivery Delivery;
			Delivery.bCannotBeRetaliatedAgainst = true;
			Delivery.bCannotCriticallyStrike = true;
			Delivery.bCarriesNoWeaponSubType = true;
			Delivery.bCannotLeech = true;
			Delivery.bIsRetaliation = true;
			// SEEN AS THE BLOCK ABOVE, for a buff that has a look for one, and then not as the general burst too: this blow names no skill.
			const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(
				Buff->DrawsItsOwnEffects() && FCataclysmSkillVisuals::HasFor(Buff->LooksAs(), ECataclysmVisualMoment::Blocked), Returned);
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Returned, Reflected, Delivery);
			Buff->BlockedDamageReflected += Reflected;
			UE_LOG(LogCataclysm, Verbose, TEXT("'%s' reflected %.1f at '%s' for a block of %.1f."), *Buff->SkillName,
				Reflected, *GetNameSafe(Returned), DamageBlocked);
		}
	}
}

float UCataclysmSelfBuffSkill::HitBonusOfMaximumHealthFor(const UAbilitySystemComponent* Source)
{
	const UCataclysmAbilitySystemComponent* Holder = Cast<const UCataclysmAbilitySystemComponent>(Source);
	if (!Holder)
	{
		return 0.0f;
	}
	float Percent = 0.0f;
	for (const FGameplayAbilitySpec& Spec : Holder->GetActivatableAbilities())
	{
		const UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance());
		if (Buff && Spec.IsActive())
		{
			Percent += FMath::Max(0.0f, Buff->Params.HitBonusOfMaximumHealthPercent);
		}
	}
	return Percent > 0.0f ? Holder->MaximumHealthNow() * Percent / 100.0f : 0.0f;
}

FName UCataclysmSelfBuffSkill::AllyArmourStackKey() const
{
	return FName(*(SkillName + TEXT("_AllyArmourIncreased")));
}

FName UCataclysmSelfBuffSkill::AllyDamageTakenStackKey() const
{
	return FName(*(SkillName + TEXT("_AllyDamageTakenLess")));
}

bool UCataclysmSelfBuffSkill::IsHelpingAtTheCast(const AActor* Ally) const
{
	return Ally && HelpedAtTheCast.ContainsByPredicate(
		[Ally](const FHelpedAtTheCast& Each) { return Each.Ally.Get() == Ally; });
}

float UCataclysmSelfBuffSkill::HealthAddedTo(const AActor* Ally) const
{
	for (const FHelpedAtTheCast& Each : HelpedAtTheCast)
	{
		if (Ally && Each.Ally.Get() == Ally)
		{
			return Each.HealthAdded;
		}
	}
	return 0.0f;
}

FVector UCataclysmSelfBuffSkill::RingTrapPoint(const FVector& Centre, const FVector& Facing, float RadiusCm, int32 Index,
											   int32 Count)
{
	// ALONG THE FLOOR, THE FIRST ALONG THE FACING, THE REST EVENLY ROUND (slice WS4c, P18; "in a ring around yourself").
	FVector Flat(Facing.X, Facing.Y, 0.0f);
	if (!Flat.Normalize())
	{
		Flat = FVector(1.0f, 0.0f, 0.0f);
	}
	const float First = FMath::Atan2(Flat.Y, Flat.X);
	const float Angle = First + 2.0f * UE_PI * static_cast<float>(Index) / static_cast<float>(FMath::Max(1, Count));
	return Centre + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * RadiusCm;
}

int32 UCataclysmSelfBuffSkill::RingTrapsStanding() const
{
	int32 Standing = 0;
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : RingTrapsThisCast)
	{
		const ACataclysmMinion* Trap = Each.Get();
		Standing += IsValid(Trap) && !Trap->IsActorBeingDestroyed() ? 1 : 0;
	}
	return Standing;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffRingOnAimedEnemyMetresStat = TEXT("buff_ring_on_aimed_enemy_metres");
const TCHAR* UCataclysmSelfBuffSkill::BuffSetOnEnemyWithinMetresStat = TEXT("buff_set_on_enemy_within_metres");
const TCHAR* UCataclysmSelfBuffSkill::BlowsThrowInsteadOfDragMetresStat = TEXT("blows_throw_instead_of_drag_metres");
const TCHAR* UCataclysmSelfBuffSkill::ThrownIntoWallDamagePercentStat = TEXT("thrown_into_wall_damage_percent");

namespace
{
	/** A self buff's row stat asked with its own tags, never below nought. */
	float SelfBuffRowStat(const UCataclysmSelfBuffSkill& Skill, const TCHAR* Stat, const FGameplayTagContainer& Tags)
	{
		const UCataclysmAbilitySystemComponent* Mine =
			Cast<UCataclysmAbilitySystemComponent>(Skill.GetAbilitySystemComponentFromActorInfo());
		return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(Stat), Tags, 0.0f)) : 0.0f;
	}
}

float UCataclysmSelfBuffSkill::SetOnEnemyCmWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Hemlock's tag set.
	return SelfBuffRowStat(*this, BuffSetOnEnemyWithinMetresStat, SkillTags) * 100.0f;
}

float UCataclysmSelfBuffSkill::ThrowsInsteadOfDragCmWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Death Grip's tag set.
	return SelfBuffRowStat(*this, BlowsThrowInsteadOfDragMetresStat, SkillTags) * 100.0f;
}

float UCataclysmSelfBuffSkill::ThrownIntoWallPercentWithRows() const
{
	return SelfBuffRowStat(*this, ThrownIntoWallDamagePercentStat, SkillTags);
}

void UCataclysmSelfBuffSkill::SetOnTheAimedEnemy()
{
	SetOnEnemyThisCast.Reset();
	const float ReachCm = SetOnEnemyCmWithRows();
	AActor* Self = Avatar();
	// ONLY A BUFF THAT LAYS A STATED AILMENT WITH EVERY BLOW, which is what the sentence moves onto the enemy: Hemlock's
	// "every blow you land while it lasts Poisons what it hits".
	if (ReachCm <= 0.0f || !Self || !Params.bEveryBlow || Params.Ailment.IsEmpty())
	{
		return;
	}
	// THE ENEMY NEAREST THE AIM WITHIN REACH OF WHERE THE USE IS CAST, as Death by a Thousand Cuts' ring picks
	// (`LeaveTrapsInARing`). None in reach: the buff stays the caster's, as it is without the row (ruled 2026-12-19).
	TArray<AActor*> InReach = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, CastOrigin(), ReachCm);
	InReach.RemoveAll([](const AActor* Enemy) { return UCataclysmSkillEffects::IsDead(Enemy); });
	if (InReach.IsEmpty())
	{
		return;
	}
	const FVector Aim = AimPoint();
	InReach.Sort([&Aim](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Aim) < FVector::DistSquared(B.GetActorLocation(), Aim);
	});
	SetOnEnemyThisCast = InReach[0];
	UCataclysmAilments::SetChanceOn(InReach[0], this, Params.Ailment);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' was set on %s: every blow that lands on it rolls %s."),
		   *SkillName, *GetNameSafe(InReach[0]), *Params.Ailment);
}

float UCataclysmSelfBuffSkill::RingOnAimedEnemyCmWithRows() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffRingOnAimedEnemyMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffPressAgainBlowPercentPerSecondStat =
	TEXT("buff_press_again_blow_percent_per_second");

float UCataclysmSelfBuffSkill::PressAgainBlowPercentPerSecond() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Battle Rage's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffPressAgainBlowPercentPerSecondStat), SkillTags, 0.0f))
		: 0.0f;
}

void UCataclysmSelfBuffSkill::InputReleased(const FGameplayAbilitySpecHandle Handle,
											const FGameplayAbilityActorInfo* ActorInfo,
											const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);
	bKeyReleasedThisUse = true;
	// AND FOR A BUFF HELD AS AN AURA, the release its next press needs before it turns the aura off (Burning Wrath's
	// skill enchantment, DEM-GAX-P-5, 2026-12-19).
	if (bHeldAsAura)
	{
		bKeyReleasedSinceHeld = true;
	}
}

void UCataclysmSelfBuffSkill::InputPressed(const FGameplayAbilitySpecHandle Handle,
										   const FGameplayAbilityActorInfo* ActorInfo,
										   const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	// A BUFF HELD AS AN AURA: THE NEXT PRESS TURNS IT OFF, AND ONLY AFTER A RELEASE, for the reason
	// `UCataclysmAuraSkill::InputPressed` gives (issue #1114): the press arrives every frame the key is held. AND THAT
	// PRESS DOES NOTHING ELSE: a press of a held aura never also strikes as Battle Rage's row would (ruled by the
	// coordinating session, 2026-12-19, when Demonic batch 4 and War batch 3 each overrode this function and the merge
	// joined them). Burning Wrath's skill enchantment, DEM-GAX-P-5.
	if (bHeldAsAura)
	{
		if (bKeyReleasedSinceHeld)
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
		}
		return;
	}

	// ANOTHER FRAME OF THE PRESS THAT CAST IT, while the key has not come up, is not a second press. Nor is any press of
	// a buff whose skill has no row, or of one not running.
	if (!bKeyReleasedThisUse || !IsActive())
	{
		return;
	}
	const float PerSecond = PressAgainBlowPercentPerSecond();
	AActor* Holder = Avatar();
	UWorld* World = GetWorld();
	if (PerSecond <= 0.0f || !Holder || !World)
	{
		return;
	}

	// THE NEAREST LIVING ENEMY WITHIN 4 METRES. With none, the press does nothing and the rage goes on (ruled
	// 2026-12-19), and the next press is still a second press.
	AActor* Nearest = nullptr;
	float NearestCm = TNumericLimits<float>::Max();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Holder, Holder->GetActorLocation(),
																	PressAgainBlowReachCm))
	{
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || AtNoHealth(Enemy))
		{
			continue;
		}
		const float Cm = FVector::Dist(Enemy->GetActorLocation(), Holder->GetActorLocation());
		if (Cm < NearestCm)
		{
			NearestCm = Cm;
			Nearest = Enemy;
		}
	}
	if (!Nearest)
	{
		UE_LOG(LogCataclysm, Log, TEXT("'%s' was pressed again with no enemy within %.0fcm; it goes on."), *SkillName,
			   PressAgainBlowReachCm);
		return;
	}

	// PRICED BY THE SECONDS LEFT, read before the blow: a kill by the blow refreshes the duration of a row stating
	// `KillRefreshesDuration`, and the buff ends below all the same.
	bKeyReleasedThisUse = false;
	const float SecondsLeft = FMath::Max(0.0f, World->GetTimerManager().GetTimerRemaining(FinishTimer));
	PressAgainBlowPercent = PerSecond * SecondsLeft;
	PressAgainStruck = Nearest;
	FCataclysmHitDelivery Delivery;
	Delivery.CritChancePercent = CritChancePercent;
	Delivery.Skill = this;
	UCataclysmSkillEffects::ApplyHit(Holder, Nearest, PressAgainBlowPercent, SkillTags, Delivery);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' was pressed again with %.2fs left: struck '%s' for %.1f%% and ended."),
		   *SkillName, SecondsLeft, *GetNameSafe(Nearest), PressAgainBlowPercent);

	// AND THE BUFF ENDS, as its time running out ends it. A blow that ended it already (a death) leaves nothing to end.
	if (IsActive())
	{
		Finish();
	}
}

const TCHAR* UCataclysmSelfBuffSkill::BuffLeapsMetresStat = TEXT("buff_leaps_metres");

float UCataclysmSelfBuffSkill::LeapsCmWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Unbroken's tag set. NEVER BELOW NOUGHT: nought or less leaps nobody.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffLeapsMetresStat), SkillTags, 0.0f)) * 100.0f : 0.0f;
}

void UCataclysmSelfBuffSkill::BlinkTheCasterTo(const FVector& Where)
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}
	const FVector From = Self->GetActorLocation();
	// AND THROUGH ANY CREATURE IN THE WAY, as every Blink of the player's passes (2026-12-13): "A Leap and a Blink clear
	// a ring of bodies". A wall still stops it.
	if (UCataclysmMovement::ClearsBodies(Self))
	{
		UCataclysmMovement::BlinkThroughEnemies(Self, Where - From);
	}
	else
	{
		UCataclysmMovement::MoveWithoutSticking(Self, Where - From);
	}
	UCataclysmMovement::NoteRelocatedInstantly(Self, From);
}

void UCataclysmSelfBuffSkill::LeaveTrapsInARing()
{
	AActor* Self = Avatar();
	if (!Self || Params.LeavesTrapsInARing <= 0 || Params.RingRadiusCm <= 0.0f)
	{
		return;
	}

	// ROUND WHERE THE USE IS CAST, the caster's own place for a press, THE FIRST ALONG THE AIM, or the way the caster faces
	// when there is no aim to read. THE ROW'S OWN RADIUS, not widened by area of effect: it says where the traps stand (a
	// judgement). Each trap is the row's own blast (`RowForALeftTrap`), placed as every left trap is (`LeaveTrapAt`).
	//
	// OR ROUND THE ENEMY NEAREST THE AIM, WITHIN THE STAT'S METRES OF THE CASTER, for a row of
	// `BuffRingOnAimedEnemyMetresStat` (Death by a Thousand Cuts, WAR-DAG-U-7, approved 2026-12-14), and round the caster
	// when no enemy stands within them (ruled), as Reaping Hour's strike chooses (`UCataclysmStrikeSkill::SwingApex`).
	FVector Centre = CastOrigin();
	if (const float OnEnemyCm = RingOnAimedEnemyCmWithRows(); OnEnemyCm > 0.0f)
	{
		TArray<AActor*> InReach = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Centre, OnEnemyCm);
		if (!InReach.IsEmpty())
		{
			const FVector Aim = AimPoint();
			InReach.Sort([&Aim](const AActor& A, const AActor& B)
			{
				return FVector::DistSquared(A.GetActorLocation(), Aim) < FVector::DistSquared(B.GetActorLocation(), Aim);
			});
			Centre = InReach[0]->GetActorLocation();
		}
	}
	RingCentreThisCast = Centre;
	FVector Facing = AimPoint() - Centre;
	Facing.Z = 0.0f;
	if (Facing.IsNearlyZero())
	{
		Facing = Self->GetActorForwardVector();
	}
	for (int32 Index = 0; Index < Params.LeavesTrapsInARing; ++Index)
	{
		if (ACataclysmMinion* Left =
				LeaveTrapAt(RingTrapPoint(Centre, Facing, Params.RingRadiusCm, Index, Params.LeavesTrapsInARing)))
		{
			RingTrapsThisCast.Add(TWeakObjectPtr<ACataclysmMinion>(Left));
		}
	}
}

ACataclysmGroundZone* UCataclysmSelfBuffSkill::CloudLaidThisCast() const
{
	return CloudThisCast.Get();
}

ACataclysmTerrain* UCataclysmSelfBuffSkill::WallRaisedThisCast() const
{
	return WallThisCast.Get();
}

namespace
{
	/** Ends what is shown on each of these that does not stay. */
	void EndOnWhoeverLeft(TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>>& Shown, TFunctionRef<bool(AActor*)> Stays)
	{
		for (auto It = Shown.CreateIterator(); It; ++It)
		{
			AActor* const One = It.Key().Get();
			// OR WEARS NOTHING ANY MORE, because none could begin or its own was ended for another: it is tried again.
			if (!IsValid(One) || UCataclysmSkillEffects::IsDead(One) || !Stays(One) || !FCataclysmSkillVisuals::IsAnySeen(It.Value()))
			{
				FCataclysmSkillVisuals::EndLasting(It.Value());
				It.RemoveCurrent();
			}
		}
	}
}

void UCataclysmSelfBuffSkill::DrawWhoItShelters()
{
	AActor* const Self = Avatar();
	UWorld* const World = GetWorld();
	const ACataclysmTerrain* const Wall = WallThisCast.Get();
	TArray<AActor*> Now;
	bool bMayChange = false;
	if (Self && World && !Params.bHeldByItsGadget && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Sheltered))
	{
		for (const FHelpedAtTheCast& Helped : HelpedAtTheCast)
		{
			if (AActor* const Ally = Helped.Ally.Get())
			{
				Now.AddUnique(Ally);
			}
		}
		bMayChange = !Now.IsEmpty();
		if (Wall && Wall->ShelterLessPercent > 0.0f)
		{
			// BEHIND IT NOW, as the wall itself would say of a blow from straight ahead.
			bMayChange = true;
			const auto IsBehind = [Wall](const AActor* One)
			{
				return Wall->Shelters(One, One->GetActorLocation() + Wall->ShelterFront * 10000.0);
			};
			TArray<AActor*> Near = UCataclysmTargeting::FindAlliesInSphere(
				World, Self, Wall->GetActorLocation(), Params.TerrainSizeCm + WallHalfRingLengthCm() + WallShelterDepthCm);
			Near.Add(Self);
			for (AActor* const One : Near)
			{
				if (IsValid(One) && IsBehind(One))
				{
					Now.AddUnique(One);
				}
			}
		}
	}
	EndOnWhoeverLeft(ShownOnItsSide, [&Now](AActor* One) { return Now.Contains(One); });
	if (Self)
	{
		const FVector Here = Self->GetActorLocation();
		Now.StableSort([&Here](const AActor& One, const AActor& Other)
		{
			return FVector::DistSquared2D(One.GetActorLocation(), Here) < FVector::DistSquared2D(Other.GetActorLocation(), Here);
		});
	}
	for (AActor* const One : Now)
	{
		if (ShownOnItsSide.Num() >= CataclysmSkillVisualRows::StruckAtOnce)
		{
			break;
		}
		if (!ShownOnItsSide.Contains(One) && !UCataclysmSkillEffects::IsDead(One))
		{
			ShownOnItsSide.Add(One, FCataclysmSkillVisuals::BeginLasting(One, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Sheltered));
		}
	}
	if (World)
	{
		FTimerManager& Timers = World->GetTimerManager();
		if (!bMayChange)
		{
			Timers.ClearTimer(ShelterDrawTimer);
		}
		else if (!Timers.IsTimerActive(ShelterDrawTimer))
		{
			Timers.SetTimer(ShelterDrawTimer, this, &UCataclysmSelfBuffSkill::DrawWhoItShelters, ShelterDrawnEverySeconds, /*bLoop=*/true);
		}
	}
}

void UCataclysmSelfBuffSkill::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	// NOBODY ASKS ANY MORE ONCE THE SKILL IS GONE, though its wall may stand.
	EndOnWhoeverLeft(ShownOnItsSide, [](AActor*) { return false; });
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UCataclysmSelfBuffSkill::RaiseItsWall()
{
	AActor* Self = Avatar();
	if (!Self || ACataclysmTerrain::KindFromCell(Params.Terrain) != ECataclysmTerrainKind::Wall
		|| Params.TerrainSizeCm <= 0.0f)
	{
		// Every self buff but Shield Wall. Groundbreaker states `Terrain=Fissure`, which its blows crack, not its cast.
		return;
	}

	// ACROSS THE AIM, IN FRONT OF WHERE THE USE IS CAST (the WS4 plan's P13): the aim along the floor, or the way the
	// caster faces when there is no aim to read, as a ring's first trap is placed. Upthrust's ridge runs ALONG its aim;
	// this one stands across it, so its two ends are worked out here.
	const FVector Centre = CastOrigin();
	FVector Front = AimPoint() - Centre;
	Front.Z = 0.0f;
	if (!Front.Normalize())
	{
		Front = Self->GetActorForwardVector();
		Front.Z = 0.0f;
		if (!Front.Normalize())
		{
			Front = FVector(1.0f, 0.0f, 0.0f);
		}
	}
	const FVector Across(-Front.Y, Front.X, 0.0f);
	const FVector Middle = Centre + Front * WallStandsOffCm;
	const float HalfLengthCm = Params.TerrainSizeCm * 0.5f;
	// OR HALF A RING ROUND THE CASTER, FACING THE AIM, OPEN BEHIND (Shield Wall's skill enchantment, WAR-SHD-S-3,
	// 2026-12-19): `LeaveTerrainAlong` bends it round its first point, its middle toward its second. See
	// `WallHalfRingLengthCm`.
	const bool bBent = WallHalfRingLengthCm() > 0.0f;
	ACataclysmTerrain* Wall = bBent ? LeaveTerrainAlong(Centre, Middle)
									: LeaveTerrainAlong(Middle - Across * HalfLengthCm, Middle + Across * HalfLengthCm);
	if (!Wall)
	{
		return;
	}
	WallThisCast = Wall;

	Wall->HoldWhatSticksFor(LooksAs(), TypeItsEffectsAreDrawnAs(), WallIsSeenToCm);

	// A WALL IS SEEN AS THE ROW'S OWN MODEL, where there is one: the straight one in its middle, the bent one from the middle of its bend. The plain
	// blocks go on stopping what they stop, and are seen where there is no model.
	if (bBent || WallRingCm() <= 0.0f)
	{
		const FVector& Stands = bBent ? Centre : Middle;
		UCataclysmMinionBodyComponent::GiveTo(*Wall, SkillRow, bBent ? FCataclysmMinionBodies::ShieldWallRound : FCataclysmMinionBodies::ShieldWall,
											  FVector(Stands.X, Stands.Y, Wall->GetActorLocation().Z),
											  static_cast<float>(Front.Rotation().Yaw),
											  Wall->FindComponentByClass<UInstancedStaticMeshComponent>());
	}

	// AND IT SHELTERS WHOEVER STANDS BEHIND IT, FROM THE FRONT, when the row says so: Shield Wall's 50.
	if (Params.WallSheltersPercent > 0.0f)
	{
		Wall->ShelterBehind(Front, Params.WallSheltersPercent, WallShelterDepthCm);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' raised a wall %.0f cm long across its aim, sheltering %.0f%% behind it."),
		   *SkillName, Params.TerrainSizeCm, Params.WallSheltersPercent);
}

void UCataclysmSelfBuffSkill::EndTheRing()
{
	if (RingTrapsThisCast.IsEmpty())
	{
		return;
	}

	// TAKEN OUT FIRST, so an end reached again from inside a trap's cast finds nothing left to end.
	TArray<TWeakObjectPtr<ACataclysmMinion>> Ring = MoveTemp(RingTrapsThisCast);
	RingTrapsThisCast.Reset();

	// NOTHING IS SET OFF WHILE THE WORLD IS BEING TORN DOWN: an ability ended by that is no frenzy ending.
	const UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}

	// P19, THE MAGNITUDE HELD ONLY WHILE THE BUFF RAN: every trap of the ring still standing goes back to its ailment's
	// normal damage, before any of them goes off. Death by a Thousand Cuts' "Each mine that detonates during the frenzy
	// applies bleed at double its normal damage", read by the coordinating session's ruling of 2026-11-29: the mines set
	// off as the frenzy ends lay it at its normal damage. In place of the plan's pointer from each trap to the buff that
	// placed it: the buff writes the figure onto its own traps as it ends, which says the same with nothing to look up.
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : Ring)
	{
		ACataclysmMinion* Trap = Each.Get();
		if (Params.bTrapMagnitudeWhileBuffRuns && IsValid(Trap) && !Trap->IsActorBeingDestroyed())
		{
			Trap->SkillTrapOwnRow.Params.AilmentMagnitude = 1.0f;
		}
	}

	// P20, THE REST GO OFF TOGETHER, each once where it stands, armed or not, and is gone.
	if (!Params.bTrapsGoOffAtEnd)
	{
		return;
	}

	// NOW, OR ON THE NEXT TICK WHILE THE CASTER'S ABILITY LIST IS LOCKED: a cancel (`CancelAbilityHandle`) and an end
	// inside another activation hold the engine's list lock, under which a trap's cast is a deferred grant that
	// `UCataclysmTriggeredSkill::Trigger` refuses (#2472), so every mine would be refused and left standing. Still all
	// together, a tick later. A judgement of slice WS4c. The magnitudes above are already set back, so a mine an enemy
	// sets off in between lays bleed at its normal damage, as one going off at the end does.
	const UCataclysmAbilitySystemComponent* Own =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	//
	// ONE GROUP, since the shotgun stat (ruled 2026-12-05): the traps go off together, so an enemy in reach of several is
	// struck by the first. Asked of this skill's tags now, while the skill is still held; a skill that can shotgun makes
	// no record. The traps an enemy set off one by one during the frenzy came one after another and make no group.
	const TSharedPtr<FCataclysmStruckOnce> Together = NewGroupRecord();
	if (Own && Own->AbilityListIsLocked())
	{
		const FString Named = SkillName;
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([Ring, Named, Together]()
		{
			SetOffTheRing(Ring, Named, Together);
		}));
		return;
	}
	SetOffTheRing(Ring, SkillName, Together);
}

int32 UCataclysmSelfBuffSkill::SetOffTheRing(const TArray<TWeakObjectPtr<ACataclysmMinion>>& Ring, const FString& Named,
											 const TSharedPtr<FCataclysmStruckOnce>& Together)
{
	int32 WentOff = 0;
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : Ring)
	{
		ACataclysmMinion* Trap = Each.Get();
		if (!IsValid(Trap) || Trap->IsActorBeingDestroyed())
		{
			continue;
		}
		// THE RING'S RECORD, held by the trap while its cast's blows land, which is inside `GoOffWhereItStands`: a strike
		// with no wind-up lands in the same call (`WhenTheSwingConnects`). Cleared after, should the trap stand on.
		Trap->WentOffTogetherWith = Together;
		if (Trap->GoOffWhereItStands())
		{
			++WentOff;
		}
		if (IsValid(Trap))
		{
			Trap->WentOffTogetherWith.Reset();
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s ended: %d of the %d traps it left in its ring were still standing and went off."),
		   *Named, WentOff, Ring.Num());
	return WentOff;
}

UCataclysmSelfBuffSkill::FAllyFigures UCataclysmSelfBuffSkill::AllyFiguresAt(float SharePercent) const
{
	// EVERY FIGURE FIRST, ONCE, each raised by the caster's `buff_potency` as a `Grants` figure is (a judgement). War
	// Shout's half of its `damage:increased:20` and `armor:increased:15` is 10 and 7.5; Phalanx Stance's 15 increased
	// damage is its `AllyIncreasedDamage`; Fortress's 30 is its `AllyDamageTakenLess`; Phalanx Stance's 20 its
	// `GadgetHealthPercent`. AT THE SHARE ASKED: the row's `AllySharePercent` at the cast, the whole at War Shout's banner.
	const AActor* Self = Avatar();
	static const FName DamageStat(TEXT("damage"));
	float SharedDamage = 0.0f;
	float SharedArmour = 0.0f;
	if (SharePercent > 0.0f)
	{
		for (const FCataclysmSkillGrant& Grant : Params.Grants)
		{
			if (Grant.IsSharedWithAllies())
			{
				(Grant.Stat == DamageStat ? SharedDamage : SharedArmour) += Grant.Value * SharePercent / 100.0f;
			}
		}
	}
	FAllyFigures Figures;
	Figures.Damage = MorePotent(Self, SkillTags, FMath::Max(0.0f, Params.AllyIncreasedDamage) + SharedDamage);
	Figures.Armour = MorePotent(Self, SkillTags, SharedArmour);
	Figures.Less = MorePotent(Self, SkillTags, Params.AllyDamageTakenLess);
	Figures.HealthShare = MorePotent(Self, SkillTags, Params.GadgetHealthPercent) / 100.0f;
	return Figures;
}

bool UCataclysmSelfBuffSkill::HelpOneAlly(AActor* Ally, const FAllyFigures& Figures, float Lasts)
{
	const AActor* Self = Avatar();
	if (!IsValid(Ally) || Ally == Self || UCataclysmSkillEffects::IsDead(Ally)
		|| UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies(Ally))
	{
		return false;
	}
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Ally));
	if (!Theirs)
	{
		return false;
	}
	using EKind = UCataclysmAbilitySystemComponent::EPlacedStackKind;
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	FHelpedAtTheCast Helped;
	Helped.Ally = Ally;

	// INCREASED DAMAGE ON THE ALLY'S OWN ABILITY SYSTEM, the route `UCataclysmAuraSkill::HelpAlliesInside` uses, which
	// a minion's blow reads (issue #1771). Scoped to nothing, so it raises all of its damage.
	if (Figures.Damage > 0.0f)
	{
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = ECataclysmStatBucket::Increased;
		Modifier.Source = ECataclysmModifierSource::SkillBuff;
		Modifier.Value = Figures.Damage;
		Helped.DamageHandle = Theirs->AddStatModifier(Modifier);
	}
	// ARMOUR AND DAMAGE TAKEN AS PLACED STACKS FOR THE BUFF'S SECONDS, because a minion has no stat line; one key a
	// skill and a cap of one, so a second cast refreshes its own and does not add to it.
	if (Figures.Armour > 0.0f)
	{
		Theirs->ReceivePlacedStack(AllyArmourStackKey(), Figures.Armour, Lasts, /*Cap=*/1, EKind::ArmourIncreased);
		Helped.bPlacedStacks = true;
	}
	if (Figures.Less > 0.0f)
	{
		Theirs->ReceivePlacedStack(AllyDamageTakenStackKey(), Figures.Less, Lasts, /*Cap=*/1, EKind::DamageTakenLess);
		Helped.bPlacedStacks = true;
	}
	// AND A GADGET'S OWN MAXIMUM AND CURRENT HEALTH, RAISED BY THE SAME AMOUNT (the ruled reading of Phalanx Stance's
	// "+20% HP"): THE MAXIMUM FIRST, so the raised health is not held to the old maximum (issue #1096's order), as
	// `ACataclysmMinion::Spawn` writes them. A full gadget stays full.
	const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(Ally);
	if (Figures.HealthShare > 0.0f && Gadget && Gadget->IsGadget() && Theirs->HasAttributeSetForAttribute(Maximum))
	{
		const float Before = Theirs->GetNumericAttribute(Maximum);
		const float Added = Before * Figures.HealthShare;
		if (Added > 0.0f)
		{
			Theirs->SetNumericAttributeBase(Maximum, Before + Added);
			Theirs->SetNumericAttributeBase(Health, Theirs->GetNumericAttribute(Health) + Added);
			Helped.HealthAdded = Added;
		}
	}
	if (Helped.DamageHandle != 0 || Helped.bPlacedStacks || Helped.HealthAdded > 0.0f)
	{
		HelpedAtTheCast.Add(Helped);
		return true;
	}
	return false;
}

void UCataclysmSelfBuffSkill::HelpAlliesAtTheCast(float Lasts)
{
	LetAlliesGo();
	AlliesHelpedAtCast = 0;
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || Params.AllyRadiusCm <= 0.0f || Lasts <= 0.0f)
	{
		return;
	}

	const FAllyFigures Figures = AllyFiguresAt(Params.AllySharePercent);

	const float WithinCm = HelpsWithinCm();

	// WHO, JUDGED ONCE, NOW, FROM THE CASTER'S OWN PLACE ("allies within 10 meters" of you): the caster's own gadgets for
	// Phalanx Stance (`ACataclysmMinion::IsGadget`: a trap and a creature are not gadgets), every ally otherwise -- the
	// owner's "minions=allies". `FindAlliesInSphere` never answers the caster itself.
	TArray<AActor*> Allies;
	if (Params.bAllyGadgetsOnly)
	{
		for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(Self, WithinCm))
		{
			const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(Each);
			if (Gadget && Gadget->IsGadget() && !Gadget->IsActorBeingDestroyed())
			{
				Allies.Add(Each);
			}
		}
	}
	else
	{
		Allies = UCataclysmTargeting::FindAlliesInSphere(World, Self, Self->GetActorLocation(), WithinCm);
	}

	for (AActor* Ally : Allies)
	{
		HelpOneAlly(Ally, Figures, Lasts);
	}
	AlliesHelpedAtCast = HelpedAtTheCast.Num();
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' laid its figures on %d all(y/ies) within %.0fcm for %.1fs."), *SkillName,
		AlliesHelpedAtCast, WithinCm, Lasts);
}

void UCataclysmSelfBuffSkill::LetOneAllyGo(const FHelpedAtTheCast& Helped)
{
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	AActor* Ally = Helped.Ally.Get();
	UCataclysmAbilitySystemComponent* Theirs =
		Ally ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Ally)) : nullptr;
	if (!Theirs)
	{
		return;
	}
	if (Helped.DamageHandle != 0)
	{
		Theirs->RemoveStatModifier(Helped.DamageHandle);
	}
	if (Helped.bPlacedStacks)
	{
		Theirs->RemovePlacedStack(AllyArmourStackKey());
		Theirs->RemovePlacedStack(AllyDamageTakenStackKey());
	}
	// THE MAXIMUM GOES BACK DOWN BY WHAT WAS ADDED, and current health is held at no more than it: health it had below
	// that is kept, so the end of the buff never kills a gadget (the ruled reading). A gadget already dead is left.
	if (Helped.HealthAdded > 0.0f && !UCataclysmSkillEffects::IsDead(Ally) && Theirs->HasAttributeSetForAttribute(Maximum)
		&& Theirs->GetNumericAttribute(Health) > 0.0f)
	{
		const float Lowered = FMath::Max(1.0f, Theirs->GetNumericAttribute(Maximum) - Helped.HealthAdded);
		Theirs->SetNumericAttributeBase(Maximum, Lowered);
		if (Theirs->GetNumericAttribute(Health) > Lowered)
		{
			Theirs->SetNumericAttributeBase(Health, Lowered);
		}
	}
}

void UCataclysmSelfBuffSkill::LetAlliesGo()
{
	for (const FHelpedAtTheCast& Helped : HelpedAtTheCast)
	{
		LetOneAllyGo(Helped);
	}
	HelpedAtTheCast.Reset();
}

const TCHAR* UCataclysmSelfBuffSkill::BuffRearHitsAfterMovingSecondsStat = TEXT("buff_rear_hits_after_moving_seconds");
const TCHAR* UCataclysmSelfBuffSkill::BuffGadgetsVolleyMetresStat = TEXT("buff_gadgets_volley_metres");

float UCataclysmSelfBuffSkill::RearHitsAfterMovingSeconds() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names Slipstream's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffRearHitsAfterMovingSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

bool UCataclysmSelfBuffSkill::StrikesFromBehindAfterMoving(const AActor* Attacker)
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Attacker));
	// BELOW NOUGHT IS "NO MOVEMENT SKILL HAS ENDED", every creature among them: nothing is walked for it.
	const float SinceTheMove = Mine ? Mine->SecondsSinceMovementSkillEnded() : -1.0f;
	if (SinceTheMove < 0.0f)
	{
		return false;
	}

	// EVERY RUNNING SELF BUFF, ASKED AFRESH, as `HeldConsumeSpreadRadiusCm` asks for Ashen Edge: a buff that lasts is an
	// active ability for as long as it lasts, so there is nothing to clear when it ends.
	for (const FGameplayAbilitySpec& Spec : Mine->GetActivatableAbilities())
	{
		const UCataclysmSelfBuffSkill* Buff =
			Spec.IsActive() ? Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
		const float Within = Buff ? Buff->RearHitsAfterMovingSeconds() : 0.0f;
		if (Within > 0.0f && SinceTheMove <= Within)
		{
			return true;
		}
	}
	return false;
}

void UCataclysmSelfBuffSkill::ShowItStrikesFromBehindNow(const AActor* User)
{
	const UCataclysmAbilitySystemComponent* const Mine = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(User));
	if (!Mine)
	{
		return;
	}
	for (const FGameplayAbilitySpec& Spec : Mine->GetActivatableAbilities())
	{
		const UCataclysmSelfBuffSkill* const Buff = Spec.IsActive() ? Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Buff && Buff->RearHitsAfterMovingSeconds() > 0.0f)
		{
			Buff->DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, User->GetActorLocation(), User->GetActorLocation(), User);
		}
	}
}

const TCHAR* UCataclysmSelfBuffSkill::BuffThirdBurningHitConsumesStat =
	TEXT("buff_third_burning_hit_consumes_more_percent");
const TCHAR* UCataclysmSelfBuffSkill::BuffKillsAddSecondsNotFervourStat = TEXT("buff_kills_add_seconds_not_fervour");
const TCHAR* UCataclysmSelfBuffSkill::BuffEndQuickShortGripSecondsStat = TEXT("buff_end_quick_short_grip_seconds");

float UCataclysmSelfBuffSkill::ThirdBurningHitMorePercent() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names Ashen Edge's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffThirdBurningHitConsumesStat), SkillTags, 0.0f)) : 0.0f;
}

UCataclysmSelfBuffSkill* UCataclysmSelfBuffSkill::CountingBurningHits(const AActor* Attacker, const AActor* Target,
																	  const UGameplayAbility* Skill)
{
	// THE CHEAPEST QUESTION FIRST: nearly every hit in the game is on something that is not burning. OR ON ONE WHOSE FIRE THIS
	// VERY BLOW'S SKILL HAS JUST PUT OUT, which it does before the blow lands (`UCataclysmSkillTemplate::ConsumeBurnFrom`).
	// AN AURA'S PULSE IS NOT A HIT (the owner, 2026-12-21), and is told by the skill that made it, as
	// `UCataclysmSkillEffects::IsAnAurasPulse` tells it.
	const UCataclysmSkillTemplate* By = Cast<UCataclysmSkillTemplate>(Skill);
	const bool bBurned = UCataclysmSkillEffects::HasTag(Target, UCataclysmSkillEffects::BurnTag())
		|| (By && By->SpendAFireTakenFrom(Target));
	if (!bBurned || Cast<UCataclysmAuraSkill>(Skill) || !UCataclysmTargeting::IsHostileTo(Target, Attacker))
	{
		return nullptr;
	}
	// AND THE HIT OF A FOLLOWER WHOSE HITS COUNT AS ITS COMMANDER'S IS COUNTED BY THE COMMANDER'S BUFF: the Ritualist's
	// Conduit, by the project owner's ruling of 2026-12-20 that every on-hit effect of the commander's fires for it.
	const AActor* CountedAs = UCataclysmCommand::CommanderCountedFor(Attacker);
	const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(CountedAs ? CountedAs : Attacker);
	if (!Mine)
	{
		return nullptr;
	}
	for (const FGameplayAbilitySpec& Spec : Mine->GetActivatableAbilities())
	{
		UCataclysmSelfBuffSkill* Buff =
			Spec.IsActive() ? Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Buff && Buff->ThirdBurningHitMorePercent() > 0.0f)
		{
			return Buff;
		}
	}
	return nullptr;
}

bool UCataclysmSelfBuffSkill::NoteBurningHitLanded(AActor* Target, float HitDamage, bool bConsumes)
{
	// THE HIT MAY HAVE ENDED THE BUFF, by what it provoked: nothing is counted for one that is down.
	if (!IsActive())
	{
		return false;
	}
	if (!bConsumes)
	{
		++BurningHitsCounted;
		return false;
	}

	// THE COUNT STARTS AGAIN WHETHER OR NOT A FIRE WAS STILL THERE: the hit was priced as the third.
	BurningHitsCounted = 0;
	if (UCataclysmSkillEffects::RemoveEffectsGranting(Target, UCataclysmSkillEffects::BurnTag()) <= 0)
	{
		return false;
	}
	++FiresConsumedByHits;
	if (Target && Avatar())
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::FireTaken, Target->GetActorLocation(), Avatar()->GetActorLocation(), Target);
	}
	// AND THE BLADE THAT TOOK IT FLARES.
	if (WeaponGlow && Avatar() && Avatar()->GetWorld())
	{
		FCataclysmSkillBodies::FlareUp(*WeaponGlow, *Avatar()->GetWorld());
	}
	// AND THE CONSUMED FIRE SPREADS AS ASHEN EDGE SAYS ANY FIRE CONSUMED WHILE IT LASTS DOES, by the buff's own area of
	// effect, never back to the enemy it was taken from.
	LastConsumedFireLit =
		SetAlightAround({Target}, HeldConsumeSpreadRadiusCm(Avatar()) * AreaOfEffectMultiplier(), HitDamage);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s': a hit consumed the fire on %s, which set %d others alight."), *SkillName,
		   *GetNameSafe(Target), LastConsumedFireLit);
	return true;
}

float UCataclysmSelfBuffSkill::SecondsAKillAddsNotFervour() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names Cold Blood's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffKillsAddSecondsNotFervourStat), SkillTags, 0.0f)) : 0.0f;
}

UCataclysmSelfBuffSkill* UCataclysmSelfBuffSkill::TakingKillsForTime(const UAbilitySystemComponent* AbilitySystem)
{
	if (!AbilitySystem)
	{
		return nullptr;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		UCataclysmSelfBuffSkill* Buff =
			Spec.IsActive() ? Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Buff && Buff->SecondsAKillAddsNotFervour() > 0.0f)
		{
			return Buff;
		}
	}
	return nullptr;
}

float UCataclysmSelfBuffSkill::ShareEveryBlowKillsBelow(const UAbilitySystemComponent* AbilitySystem)
{
	float Share = 0.0f;
	if (!AbilitySystem)
	{
		return Share;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		const UCataclysmSelfBuffSkill* Buff =
			Spec.IsActive() ? Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Buff && Buff->Params.bEveryBlow)
		{
			Share += Buff->Params.KillsBelowPercent;
		}
	}
	return Share;
}

void UCataclysmSelfBuffSkill::PassOnTheHealthOfTheEaten(const UAbilitySystemComponent* Eater, const AActor* Eaten,
														 const FVector& Where, float Health)
{
	if (!Eater || Health <= 0.0f)
	{
		return;
	}
	// GATHERED FIRST: the damage passed on may kill, and what a death sets off may give or take a skill.
	TArray<const UCataclysmSelfBuffSkill*> Kills;
	for (const FGameplayAbilitySpec& Spec : Eater->GetActivatableAbilities())
	{
		const UCataclysmSelfBuffSkill* Buff =
			Spec.IsActive() ? Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Buff && Buff->Params.bEveryBlow && Buff->Params.KillsBelowPercent > 0.0f)
		{
			Kills.Add(Buff);
		}
	}
	for (const UCataclysmSelfBuffSkill* Buff : Kills)
	{
		if (IsValid(Buff))
		{
			Buff->PassTheHealthLeftOn(Buff->Avatar(), Eaten, Where, Health);
		}
	}
}

void UCataclysmSelfBuffSkill::LengthenForAKill()
{
	// "UP TO 12 SECONDS" IS THE WHOLE BUFF, a judgement: what it was cast with and every second a kill has added.
	// `LengthenBy` refuses nought and below, so a buff already that long is left as it is.
	LengthenBy(FMath::Min(SecondsAKillAddsNotFervour(), MostSecondsWithKills - TotalDuration));
}

float UCataclysmSelfBuffSkill::QuickShortGripSeconds() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names Grim Reach's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffEndQuickShortGripSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

const TCHAR* UCataclysmSelfBuffSkill::BuffEndDragsWithinMetresStat = TEXT("buff_end_drags_within_metres");
const TCHAR* UCataclysmSelfBuffSkill::BuffEndKnocksDownSecondsStat = TEXT("buff_end_knocks_down_seconds");

void UCataclysmSelfBuffSkill::DragAtItsEnd()
{
	AActor* Self = Avatar();
	const float WithinCm = AreaFromWornRowsCm(BuffEndDragsWithinMetresStat);
	if (WithinCm <= 0.0f || !Self || UCataclysmSkillEffects::IsDead(Self))
	{
		return;
	}
	// TO THE HOLDER'S FEET, whoever cast it: the buff is on the holder. MOVED BEFORE HELD, as every blow that does both.
	// OUTSIDE THE HALVING, ruled by the coordinating session 2026-12-23: the buff's own blows drag the same enemies for its
	// whole length, so a halved last drag would move them a few centimetres, and "dragged to your feet" must be true.
	const float Seconds = FromWornRows(BuffEndKnocksDownSecondsStat);
	for (AActor* Each : DragToward(Self->GetActorLocation(), WithinCm, /*MostCm=*/0.0f, /*bBeforeTheStrike=*/false,
								   [](const AActor*) { return false; }, /*bOutsideTheHalving=*/true))
	{
		if (Seconds > 0.0f && IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each))
		{
			UCataclysmSkillEffects::ApplyKnockdown(Self, Each, Seconds, /*DamageDealt=*/0.0f, /*bKnockdownIsDesigned=*/true);
		}
	}
}

const TCHAR* UCataclysmSelfBuffSkill::HitsAgainPassesOnWithinMetresStat = TEXT("hits_again_passes_on_within_metres");
const TCHAR* UCataclysmSelfBuffSkill::StoreBurstsAtEndWithinMetresStat = TEXT("store_bursts_at_end_within_metres");

void UCataclysmSelfBuffSkill::BurstTheStoreAtItsEnd()
{
	AActor* Self = Avatar();
	const float WithinCm = AreaFromWornRowsCm(StoreBurstsAtEndWithinMetresStat);
	const float Left = Stored;
	if (WithinCm <= 0.0f || Left <= 0.0f || !Self || UCataclysmSkillEffects::IsDead(Self))
	{
		return;
	}
	// EMPTIED FIRST, so nothing a burst sets off spends it a second time.
	Stored = 0.0f;
	FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::NotAHit(FName(*SkillName));
	Delivery.Skill = this;
	for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Self->GetActorLocation(), WithinCm))
	{
		if (IsValid(Each) && !UCataclysmSkillEffects::IsDead(Each))
		{
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Each, Left, Delivery);
		}
	}
}

void UCataclysmSelfBuffSkill::SlideTheGripBack()
{
	const float Seconds = QuickShortGripSeconds();
	const AActor* Self = Avatar();
	UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
	UWorld* World = GetWorld();
	if (Seconds <= 0.0f || !Mine || !World || UCataclysmSkillEffects::IsDead(Self))
	{
		return;
	}

	// A SECOND END WITHIN THE SECONDS STARTS THEM AGAIN rather than laying a second pair.
	LetTheShortGripGo();

	FCataclysmStatModifier Quicker;
	Quicker.Bucket = ECataclysmStatBucket::Increased;
	Quicker.Source = ECataclysmModifierSource::SkillBuff;
	Quicker.Value = ShortGripIncreasedAttackSpeed;
	FCataclysmStatModifier Shorter;
	Shorter.Bucket = ECataclysmStatBucket::Flat;
	Shorter.Source = ECataclysmModifierSource::SkillBuff;
	Shorter.Value = -ShortGripLessReachCm;
	// TO MELEE ATTACKS ALONE, as Grim Reach's own 3 metres reach only those (`MeleeReachBonusCm`).
	const FGameplayTag Melee = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
	if (Melee.IsValid())
	{
		Shorter.RequiredTags.AddTag(Melee);
	}
	for (const int32 Laid : {Mine->AddSkillBuffStatLine(FName(TEXT("attack_speed")), Quicker),
							 Mine->AddSkillBuffStatLine(FName(MeleeReachCentimetresStat), Shorter)})
	{
		if (Laid != 0)
		{
			ShortGripLines.Add(Laid);
		}
	}

	// THE TIMER IS HELD ON THE ABILITY SYSTEM AND NOT ON THIS SKILL: the engine clears an ability's own timers as its use
	// ends, which is now, and the skill may be taken off its key before the seconds are up. The lines go by their handles.
	const TWeakObjectPtr<UCataclysmSelfBuffSkill> This(this);
	const TArray<int32> Lines = ShortGripLines;
	World->GetTimerManager().SetTimer(ShortGripTimer, FTimerDelegate::CreateWeakLambda(Mine, [Mine, This, Lines]()
	{
		for (const int32 Line : Lines)
		{
			Mine->RemoveSkillBuffStatLine(Line);
		}
		if (This.IsValid())
		{
			This->ShortGripLines.Reset();
		}
	}), Seconds, /*bLoop=*/false);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' ended: %.0f%% faster and %.0fcm less melee reach for %.1fs."), *SkillName,
		   ShortGripIncreasedAttackSpeed, ShortGripLessReachCm, Seconds);
}

void UCataclysmSelfBuffSkill::LetTheShortGripGo()
{
	if (UCataclysmAbilitySystemComponent* Mine =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar())))
	{
		for (const int32 Line : ShortGripLines)
		{
			Mine->RemoveSkillBuffStatLine(Line);
		}
	}
	ShortGripLines.Reset();
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShortGripTimer);
	}
}

float UCataclysmSelfBuffSkill::GadgetsVolleyCm() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names Phalanx Stance's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	const float Metres =
		Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffGadgetsVolleyMetresStat), SkillTags, 0.0f)) : 0.0f;
	return FCataclysmRowAreas::GrownCm(FName(BuffGadgetsVolleyMetresStat), Metres * 100.0f, *this);
}

void UCataclysmSelfBuffSkill::FireTheGadgetsVolley()
{
	GadgetsFiredAtCast = 0;
	GadgetVolleyBlows = 0;
	const AActor* Self = Avatar();
	const float WithinCm = GadgetsVolleyCm();
	if (!Self || WithinCm <= 0.0f)
	{
		return;
	}

	// THE LIST IS TAKEN ONCE, FROM THE CASTER'S OWN PLACE, as `HelpAlliesAtTheCast` takes it. Weakly held: a volley can
	// set off something that ends another gadget of the list.
	TArray<TWeakObjectPtr<ACataclysmMinion>> Gadgets;
	for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(Self, WithinCm))
	{
		ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(Each);
		if (Gadget && Gadget->IsGadget())
		{
			Gadgets.Add(Gadget);
		}
	}
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : Gadgets)
	{
		ACataclysmMinion* Gadget = Each.Get();
		// ONE THAT CANNOT ACT FIRES NOTHING, as the timed volley's clock has it. ONE THAT CASTS A SKILL IS KEPT and fires as
		// this activation ends, because it locks the caster's ability list (`FireVolley`, 2026-12-21): it is counted among
		// the gadgets here, and its attacks are not.
		if (!IsValid(Gadget) || Gadget->IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(Gadget)
			|| UCataclysmSkillEffects::CannotAct(Gadget))
		{
			continue;
		}
		GadgetVolleyBlows += Gadget->FireVolley();
		++GadgetsFiredAtCast;
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' had %d gadget(s) fire, with %d attack(s) made at once."), *SkillName,
		   GadgetsFiredAtCast, GadgetVolleyBlows);
}

const TCHAR* UCataclysmSelfBuffSkill::BuffPlantedAsBannerMetresStat = TEXT("buff_planted_as_banner_metres");

const TCHAR* const UCataclysmSelfBuffSkill::BannerRingFallbackHex = TEXT("99A6B3");

float UCataclysmSelfBuffSkill::BannerReachCmWithRows() const
{
	// ASKED WITH THE BUFF'S OWN TAGS: the row names War Shout's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	const float Metres =
		Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BuffPlantedAsBannerMetresStat), SkillTags, 0.0f)) : 0.0f;
	return FCataclysmRowAreas::GrownCm(FName(BuffPlantedAsBannerMetresStat), Metres * 100.0f, *this);
}

void UCataclysmSelfBuffSkill::RaiseTheBanner()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	LetAlliesGo();
	AlliesHelpedAtCast = 0;
	if (!Self || !World || BannerReachCm <= 0.0f)
	{
		return;
	}

	// THE CASTER STANDS AT THE BANNER AS IT GOES UP, and `LayGrants` has laid what it holds there. A free start given
	// another origin plants the banner there, and the first tending lifts the caster's grants if it stands outside.
	bCasterAtTheBanner = true;

	// ITS REACH DRAWN ON THE FLOOR, IN THE WAR COLOUR: the element's primary colour, as sRGB hex.
	FLinearColor Primary;
	FLinearColor Secondary;
	FString Hex = BannerRingFallbackHex;
	if (UCataclysmElementVisuals::ColoursFor(FName(TEXT("War")), Primary, Secondary))
	{
		const FColor Shown = Primary.ToFColor(/*bSRGB=*/true);
		Hex = FString::Printf(TEXT("%02X%02X%02X"), Shown.R, Shown.G, Shown.B);
	}
	BannerRing = ACataclysmTelegraphMarker::ShowAuraRing(Self, BannerAt, BannerReachCm, *Hex);

	TendTheBanner();
	World->GetTimerManager().SetTimer(BannerTimer, this, &UCataclysmSelfBuffSkill::TendTheBanner,
									  BannerCheckEverySeconds, /*bLoop=*/true);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' planted its banner at (%.0f, %.0f), reaching %.0fcm."), *SkillName, BannerAt.X,
		   BannerAt.Y, BannerReachCm);
}

void UCataclysmSelfBuffSkill::TendTheBanner()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || !bBannerThisUse || !IsActive())
	{
		return;
	}

	// THE CASTER: within reach of the banner, or not.
	const bool bInside = FVector::Dist(Self->GetActorLocation(), BannerAt) <= BannerReachCm;
	if (bInside != bCasterAtTheBanner)
	{
		bCasterAtTheBanner = bInside;
		if (bInside)
		{
			LayGrants();
		}
		else
		{
			LiftGrants();
		}
	}

	// THE ALLIES WITHIN REACH NOW, by the same measure as the caster's.
	TArray<AActor*> Inside = UCataclysmTargeting::FindAlliesInSphere(World, Self, BannerAt, BannerReachCm);
	Inside.RemoveAll([this](const AActor* Ally)
	{
		return !IsValid(Ally) || FVector::Dist(Ally->GetActorLocation(), BannerAt) > BannerReachCm;
	});

	// AN ALLY GONE, DEAD OR OUTSIDE GIVES THE BONUS BACK.
	for (int32 Index = HelpedAtTheCast.Num() - 1; Index >= 0; --Index)
	{
		AActor* Ally = HelpedAtTheCast[Index].Ally.Get();
		if (!Ally || UCataclysmSkillEffects::IsDead(Ally) || !Inside.Contains(Ally))
		{
			LetOneAllyGo(HelpedAtTheCast[Index]);
			HelpedAtTheCast.RemoveAt(Index);
		}
	}

	// AND AN ALLY INSIDE THAT HOLDS NONE TAKES THE WHOLE BONUS, for the seconds the buff has left.
	const float Left = World->GetTimerManager().IsTimerActive(FinishTimer)
		? World->GetTimerManager().GetTimerRemaining(FinishTimer)
		: TotalDuration;
	if (Left > 0.0f)
	{
		const FAllyFigures Whole = AllyFiguresAt(100.0f);
		for (AActor* Ally : Inside)
		{
			if (!IsHelpingAtTheCast(Ally))
			{
				HelpOneAlly(Ally, Whole, Left);
			}
		}
	}
	AlliesHelpedAtCast = HelpedAtTheCast.Num();
	DrawWhoItShelters();
}

void UCataclysmSelfBuffSkill::TakeDownTheBanner()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BannerTimer);
	}
	if (ACataclysmTelegraphMarker* Ring = BannerRing.Get())
	{
		Ring->Dismiss();
	}
	BannerRing.Reset();
	bCasterAtTheBanner = false;
}

void UCataclysmSelfBuffSkill::RefreshDurationForAKill()
{
	UWorld* World = GetWorld();
	if (!World || LastsThisCast <= 0.0f)
	{
		return;
	}
	const float Remaining = World->GetTimerManager().GetTimerRemaining(FinishTimer);
	if (Remaining <= 0.0f)
	{
		// Already finishing, as `NoteKill` says of Butcher's Heat: a kill after the end does not bring the buff back.
		return;
	}

	// THE TIME LEFT GOES BACK TO THE WHOLE, AND THE TOTAL GROWS BY WHAT HAD RUN. A timer manager cannot add to a running
	// timer, so the timer is set again, as `NoteKill` sets Butcher's Heat's.
	//
	// THE STATUS TAG A ROW'S `Effect` LAYS IS NOT LENGTHENED, as Butcher's Heat's `DurationPer` does not lengthen it:
	// Battle Rage states no `Effect`. A row stating both would lose its tag at the first duration's end.
	TotalDuration += LastsThisCast - Remaining;
	++KillRefreshes;
	World->GetTimerManager().SetTimer(
		FinishTimer, this, &UCataclysmSelfBuffSkill::Finish, LastsThisCast, /*bLoop=*/false);
}

int32 UCataclysmSelfBuffSkill::TauntWhatIsNear()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	// A CONE WHEN A ROW GIVES BOTH ITS LENGTH AND ITS ANGLE (Warcry's skill enchantment, WAR-HAM-P-2, 2026-12-12), from
	// where the use is cast toward the aim, with the strike's own cone test; the round radius otherwise.
	const float ConeCm = TauntConeCm();
	const float ConeDegrees = TauntConeDegrees();
	const bool bCone = ConeCm > 0.0f && ConeDegrees > 0.0f;
	if (!Params.bTaunts || Params.TauntSeconds <= 0.0f || !Self || !World || (!bCone && ScaledRadiusCm() <= 0.0f))
	{
		return 0;
	}

	// THE SAME TAUNT A SUMMON'S AND A DEPLOYABLE'S MINIONS LAY (`ACataclysmMinion::RowTauntStep`), WITH THE CASTER AS ITS
	// TAUNTER: `ApplyTaunt` refuses what it refuses for them, and `ACataclysmEnemyController::ChooseTarget` makes a
	// taunted creature go for the caster wherever it stands. ONCE, not once a beat as a minion's: the row says it taunts
	// at the cry, for the seconds it states. THE ROW'S SECONDS, NOT LENGTHENED by `buff_duration`, which lengthens the
	// buff the caster wears and not a crowd control laid on an enemy; crowd-control resistance shortens it inside
	// `ApplyTaunt`, as for every taunt. MEASURED FROM WHERE THE USE IS CAST, as the count above is.
	const FVector From = CastOrigin();
	const TArray<AActor*> Searched = bCone
		? UCataclysmTargeting::FindEnemiesInCone(World, Self, From, AimDirection(), ConeCm, ConeDegrees)
		: UCataclysmTargeting::FindEnemiesInSphere(World, Self, From, ScaledRadiusCm());
	int32 Landed = 0;
	for (AActor* Enemy : Searched)
	{
		Landed += UCataclysmTaunt::ApplyTaunt(Self, Enemy, Params.TauntSeconds) ? 1 : 0;
	}

	// NO AREA IS DRAWN where it searched, cone or circle: the owner, 2026-12-14, chose no floor circle on any player
	// skill. That reverses the coordinating session's ruling of 2026-12-12, which drew both.
	TauntsLandedAtCast += Landed;
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' taunted %d enem%s for %.1fs."), *SkillName, Landed,
		   Landed == 1 ? TEXT("y") : TEXT("ies"), Params.TauntSeconds);
	return Landed;
}

const TCHAR* UCataclysmSelfBuffSkill::TauntConeMetresStat = TEXT("taunt_cone_metres");
const TCHAR* UCataclysmSelfBuffSkill::TauntConeDegreesStat = TEXT("taunt_cone_degrees");

float UCataclysmSelfBuffSkill::TauntConeCm() const
{
	// ASKED AS `UCataclysmMovementSkill::MarkAtAimWithRowsCm` ASKS, with the skill's tags.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(TauntConeMetresStat), SkillTags, 0.0f) : 0.0f;
	return FCataclysmRowAreas::GrownCm(FName(TauntConeMetresStat), FMath::Max(0.0f, Metres) * 100.0f, *this);
}

float UCataclysmSelfBuffSkill::TauntConeDegrees() const
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	return FMath::Max(0.0f, Mine ? Mine->StatForSkill(FName(TauntConeDegreesStat), SkillTags, 0.0f) : 0.0f);
}

float UCataclysmSelfBuffSkill::SecondsLeft() const
{
	const UWorld* World = GetWorld();
	if (!World || !IsActive())
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, World->GetTimerManager().GetTimerRemaining(FinishTimer));
}

// ==========================================================================
// Movement -- Infernal Plunge, Cinder Rush, Emberstep
// ==========================================================================

const TCHAR* UCataclysmMovementSkill::PullsNearbyOnArrivalStat = TEXT("movement_pulls_nearby_on_arrival");
const TCHAR* UCataclysmMovementSkill::PathDamagePercentStat = TEXT("movement_path_damage_percent");
const TCHAR* UCataclysmMovementSkill::RandomDirectionStat = TEXT("movement_random_direction");
const TCHAR* UCataclysmMovementSkill::ExplodesAtBothEndsStat = TEXT("movement_explodes_at_both_ends");
const TCHAR* UCataclysmMovementSkill::ChargeTurnDegreesStat = TEXT("charge_turn_degrees");
const TCHAR* UCataclysmMovementSkill::MovementDriftsBackStat = TEXT("movement_drifts_back");

const TCHAR* UCataclysmMovementSkill::MovementArrivalBringsAMinionStat = TEXT("movement_arrival_brings_a_minion");

bool UCataclysmMovementSkill::ArrivalBringsAMinion() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Danse Macabre's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(MovementArrivalBringsAMinionStat), SkillTags, 0.0f) > 0.0f;
}

ACataclysmMinion* UCataclysmMovementSkill::BringAMinionBeside(const AActor* Struck)
{
	LastBroughtMinion.Reset();
	AActor* Self = Avatar();
	if (!Self || !IsValid(Struck))
	{
		return nullptr;
	}

	// THE CASTER'S LIVING MINIONS, NEAREST THE CASTER FIRST (`ThingsCommandedBy` answers in that order, dead left out).
	TArray<ACataclysmMinion*> Minions;
	for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Self))
	{
		if (ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower))
		{
			Minions.Add(Minion);
		}
	}
	if (Minions.IsEmpty())
	{
		return nullptr;
	}

	// THE NEAREST NOT YET MOVED THIS ROUND; AND WHEN EVERY ONE HAS BEEN, THE ROUND BEGINS AGAIN (ruled 2026-12-19).
	ACataclysmMinion* Chosen = nullptr;
	for (ACataclysmMinion* Minion : Minions)
	{
		if (!BroughtThisRound.Contains(TWeakObjectPtr<ACataclysmMinion>(Minion)))
		{
			Chosen = Minion;
			break;
		}
	}
	if (!Chosen)
	{
		BroughtThisRound.Reset();
		Chosen = Minions[0];
	}

	UCataclysmMovement::PlaceBeside(Chosen, Struck);
	BroughtThisRound.Add(Chosen);
	LastBroughtMinion = Chosen;
	++MinionsBrought;
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' brought minion '%s' beside '%s'."), *SkillName, *Chosen->GetName(),
		   *Struck->GetName());
	return Chosen;
}

const TCHAR* UCataclysmMovementSkill::MovementTrapsBesidePassedEnemiesStat =
	TEXT("movement_traps_beside_passed_enemies");

int32 UCataclysmMovementSkill::TrapsBesidePassedEnemies() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Vanishing Trap's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0, FMath::FloorToInt(
					  Mine->StatForSkill(FName(MovementTrapsBesidePassedEnemiesStat), SkillTags, 0.0f) + 0.001f))
				: 0;
}
const TCHAR* UCataclysmMovementSkill::MovementReturnsWithinSecondsStat = TEXT("movement_returns_within_seconds");
const TCHAR* UCataclysmMovementSkill::MovementLeapsBackwardStat = TEXT("movement_leaps_backward");

const TCHAR* UCataclysmMovementSkill::MovementRushesWhileHeldStat = TEXT("movement_rushes_while_held");
const TCHAR* UCataclysmMovementSkill::MovementRushMetresStat = TEXT("movement_rush_metres");

int32 UCataclysmMovementSkill::RushesWhileHeld() const
{
	if (Params.MovementMode != ECataclysmMovementMode::Charge || Params.Duration > 0.0f || ChainsFromEnemyToEnemy())
	{
		return 1;
	}
	return FMath::Max(1, FMath::RoundToInt(WornRowStat(MovementRushesWhileHeldStat)));
}

float UCataclysmMovementSkill::RushCm() const
{
	const float Metres = WornRowStat(MovementRushMetresStat);
	return Metres > 0.0f ? FMath::Min(ScaledRangeCm(), Metres * 100.0f) : ScaledRangeCm();
}

bool UCataclysmMovementSkill::LeapsBackward() const
{
	return Params.MovementMode == ECataclysmMovementMode::Leap && WornRowStat(MovementLeapsBackwardStat) > 0.0f;
}

bool UCataclysmMovementSkill::TakesTimeInTheAir() const
{
	const bool bLeapsOrDarts = Params.MovementMode == ECataclysmMovementMode::Leap
		|| (Params.MovementMode == ECataclysmMovementMode::Charge && Params.Duration <= 0.0f);
	return bLeapsOrDarts && Cast<ACataclysmPlayerCharacter>(Avatar()) && !bFreeRepeatHasOrigin
		&& FreeRepeatCastBy.IsExplicitlyNull() && !bBurstingFromTheSink && !UsedForALethalHitFrom.IsSet();
}

bool UCataclysmMovementSkill::IsInTheAir(const AActor* Who)
{
	const UAbilitySystemComponent* AbilitySystem =
		Cast<ACataclysmPlayerCharacter>(Who) ? UCataclysmTargeting::AbilitySystemOf(Who) : nullptr;
	if (!AbilitySystem)
	{
		return false;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		const UCataclysmMovementSkill* Running =
			Spec.IsActive() ? Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Running && Running->bInTheAir)
		{
			return true;
		}
	}
	return false;
}

void UCataclysmMovementSkill::ForgetItsOwnKeyInTheAir(const AActor* Who)
{
	UAbilitySystemComponent* const AbilitySystem =
		Cast<ACataclysmPlayerCharacter>(Who) ? UCataclysmTargeting::AbilitySystemOf(Who) : nullptr;
	if (!AbilitySystem)
	{
		return;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (UCataclysmMovementSkill* const Running = Spec.IsActive() ? Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance()) : nullptr)
		{
			Running->bPressedAgainInTheAir = false;
		}
	}
}

bool UCataclysmMovementSkill::ItsOwnKeyWaitsInTheAir(const AActor* Who)
{
	const UAbilitySystemComponent* const AbilitySystem =
		Cast<ACataclysmPlayerCharacter>(Who) ? UCataclysmTargeting::AbilitySystemOf(Who) : nullptr;
	return AbilitySystem && AbilitySystem->GetActivatableAbilities().ContainsByPredicate([](const FGameplayAbilitySpec& Spec)
	{
		const UCataclysmMovementSkill* const Running =
			Spec.IsActive() ? Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance()) : nullptr;
		return Running && Running->bInTheAir && Running->bPressedAgainInTheAir;
	});
}

bool UCataclysmMovementSkill::BeginTheLeap(const FVector& From, const FVector& To)
{
	ACataclysmPlayerCharacter* const Self = Cast<ACataclysmPlayerCharacter>(Avatar());
	UWorld* const World = GetWorld();
	const float Seconds = ScaledByAttackSpeed(LeapSeconds);
	if (!Self || !World || Seconds <= 0.0f || !TakesTimeInTheAir())
	{
		return false;
	}

	// MOVED NOW, by the move every leap makes: through enemies, stopped by a wall, and out of any body it ends inside. A CHARGE ONLY WHEN
	// IT PASSES THROUGH ENEMIES (`ActivateAbility` says when); another stops at the first body on its way, as before.
	const bool bCharges = Params.MovementMode == ECataclysmMovementMode::Charge;
	const bool bThrough = !bCharges || Params.bPassesThroughEnemies || PassesThroughEnemies() || GoesForwardThroughEnemiesFor(Self, SkillTags);
	ChargesAt = bCharges ? RequiredEnemyFrom(From) : nullptr;
	if (bThrough)
	{
		PassThroughEnemies(true);
	}
	FHitResult Met;
	bLeapMetAWall = UCataclysmMovement::MoveWithoutSticking(Self, To - From, &Met);
	if (bThrough)
	{
		PassThroughEnemies(false);
		StepOutOfEnemies(From);
	}
	if (bCharges && !bThrough && !ChargesAt.IsValid() && Met.bBlockingHit && UCataclysmTargeting::IsHostileTo(Met.GetActor(), Self))
	{
		ChargesAt = Met.GetActor();
	}
	LeapLandsAt = Self->GetActorLocation();
	BurnedAtThePress.Reset();
	if (bCharges && Params.bConsumeBurn)
	{
		TArray<AActor*> OnTheWay = UCataclysmTargeting::FindEnemiesInLine(World, Self, From, To, ScaledRadiusCm());
		OnTheWay.AddUnique(ChargesAt.Get());
		for (AActor* const One : OnTheWay)
		{
			if (One && UCataclysmSkillEffects::HasTag(One, UCataclysmSkillEffects::BurnTag()))
			{
				BurnedAtThePress.Add(One);
			}
		}
	}
	ArrivedAt = LeapLandsAt;
	FlightStart = From;
	FlightAimedAt = To;
	bInTheAir = true;
	bKeyCameUpInTheAir = false;
	bPressedAgainInTheAir = false;
	FloorsBeforeTheLeap = Self->TimesPutOnAFloor();
	if (UCharacterMovementComponent* const Moves = Self->GetCharacterMovement())
	{
		Moves->StopMovementImmediately();
	}

	// DRAWN FROM THE FIRST FRAME, so the landing draws only its own.
	bFlightIsDrawn = true;
	if (bCharges)
	{
		// THE BODY LOOKS WHERE IT RUNS, which is not where the player points when the row goes to an enemy.
		const FVector Way = LeapLandsAt - From;
		if (Way.Size2D() > 1.0)
		{
			Self->SetActorRotation(FRotator(0.0, Way.Rotation().Yaw, 0.0));
		}
		DrawItsOwnEffects(ECataclysmVisualMoment::Leave, From, LeapLandsAt, Self);
		FCataclysmSkillVisuals::EndLasting(FlightEffects);
		FlightEffects = FCataclysmSkillVisuals::BeginLasting(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Carried);
	}
	else
	{
		DrawTheDeparture(From, LeapLandsAt);
		FCataclysmSkillVisuals::EndLasting(FlightEffects);
		// A LEAP AN ENCHANTMENT HAS MADE MUCH LONGER trails fire through the air (Crater's, 2026-12-23).
		if (ScaledRangeCm() >= Params.RangeCm * SeenAsALongLeap)
		{
			FlightEffects = FCataclysmSkillVisuals::BeginLasting(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Carried);
		}
	}
	// ON THE BODY THAT RUNS OR FLIES and not on the character, which stands at the end already. Hung there while the body is still in its place.
	for (const TWeakObjectPtr<UObject>& One : FlightEffects)
	{
		if (USceneComponent* const Effect = Cast<USceneComponent>(One.Get()))
		{
			Effect->AttachToComponent(Self->GetMesh(), FAttachmentTransformRules::KeepWorldTransform);
		}
		else if (AActor* const Model = Cast<AActor>(One.Get()))
		{
			Model->AttachToComponent(Self->GetMesh(), FAttachmentTransformRules::KeepWorldTransform);
		}
	}
	Self->FlyTheBodyHereFrom(From, Seconds, (bCharges || Ploughs()) ? 0.0f : LeapHighestCm);
	if (bCharges && FCataclysmSkillMovements::Find(LooksAs(), ECataclysmMovementPart::Held, 0))
	{
		// A CHARGE IS RUN, as a walked one is: into it, and round and round for as long as the way is. The movement such a skill has for the
		// air belongs to the leap an enchantment makes of it (Nail Down's vault).
		MakeItsOwnMovement(ECataclysmMovementPart::SetsOff);
		HoldItsMovement();
	}
	else
	{
		MakeItsOwnMovement(ECataclysmMovementPart::Air, Seconds);
	}
	// ITS WEAPON IS HOTTEST AS IT LANDS. The glow laid at the press is for a leap that strikes at once, and this one takes its place.
	if (FCataclysmSkillBodies::WeaponHeatOf(LooksAs()) && DrawsItsOwnEffects() && !bFreeRepeatHasOrigin)
	{
		WeaponGlow = FCataclysmSkillBodies::HeatWeapon(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), Seconds);
	}

	// THE PLAYER'S OTHER SKILLS WAIT UNTIL IT LANDS, and no longer: Open Grave's leap back runs on for seconds after that.
	// Never for a free start, as `NoteNobodyLeftToStrike`.
	UCataclysmAbilitySystemComponent* const User =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (User && !bFreeRepeat)
	{
		User->NoteSkillUseBegan(GetCurrentAbilitySpecHandle(), 0.0f, /*bWholeRunBlocks=*/true);
	}

	// A TIMER `EndAbility` CLEARS BY NAME, so a leap that is cut short strikes nothing, as every other move cut short.
	World->GetTimerManager().SetTimer(StopTimer, this, &UCataclysmMovementSkill::LandTheLeap, Seconds, /*bLoop=*/false);
	return true;
}

void UCataclysmMovementSkill::LandTheLeap()
{
	if (!bInTheAir || !IsActive())
	{
		return;
	}
	const FGameplayAbilitySpecHandle Handle = GetCurrentAbilitySpecHandle();
	// THE DUNGEON PUT IT AT A FLOOR'S ENTRANCE IN THE AIR: there is nothing to land on where it was going, and its blow belongs to no other
	// place. A push is no such thing, nor a move by the player's own item or class: the blow lands where the character then stands.
	if (const ACataclysmPlayerCharacter* const Leaper = Cast<ACataclysmPlayerCharacter>(Avatar());
		Leaper && Leaper->TimesPutOnAFloor() != FloorsBeforeTheLeap)
	{
		UE_LOG(LogCataclysm, Log, TEXT("'%s' was put at a floor's entrance in the air and strikes nobody."), *SkillName);
		EndAbility(Handle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, /*bWasCancelled=*/true);
		return;
	}
	bInTheAir = false;
	UCataclysmAbilitySystemComponent* const Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (ACataclysmPlayerCharacter* const Self = Cast<ACataclysmPlayerCharacter>(Avatar()))
	{
		Self->LandTheBody();
	}
	FCataclysmSkillVisuals::EndLasting(FlightEffects);
	// A LEAP THAT GOES ON FROM ENEMY TO ENEMY keeps the others waiting to its end, as before.
	if (Mine && !ItsWholeRunBlocksOtherSkills())
	{
		Mine->NoteSkillUseEnded(Handle);
	}
	bLandingFromTheFlight = true;
	ActivateAbility(Handle, GetCurrentActorInfo(), GetCurrentActivationInfo(), nullptr);
	bLandingFromTheFlight = false;

	// ITS OWN KEY, PRESSED IN THE AIR, IS ANSWERED NOW: the leap back that a row gives, or the next use.
	if (bPressedAgainInTheAir)
	{
		bPressedAgainInTheAir = false;
		if (bMayReturn && IsActive())
		{
			LeapBack();
		}
		else if (Mine && !IsActive())
		{
			Mine->SaveThePress(Handle);
		}
	}
	// AND WHAT FOLLOWS THE USE STARTS, now that its blow has fallen, as behind a swing (`WhenTheSwingConnects`).
	if (Mine)
	{
		Mine->StartWhatFollowsTheUse();
	}
}

void UCataclysmMovementSkill::DrawTheDeparture(const FVector& From, const FVector& To)
{
	const bool bADecoyWillStandThere = Params.MovementMode == ECataclysmMovementMode::Blink && DecoySecondsWithRows() > 0.0f
		&& FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Stands);
	if (!bADecoyWillStandThere)
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Leave, From, To, Avatar());
	}
	DrawTheWay(From, To);
}

void UCataclysmMovementSkill::DrawTheWay(const FVector& From, const FVector& To)
{
	// THE LINE BETWEEN THEM STOPS SHORT OF THE BODY that came out, or its fire lies over it.
	const FVector Back = From - To;
	DrawItsOwnEffects(ECataclysmVisualMoment::Way, From,
					  To + Back.GetSafeNormal2D() * FMath::Min(StopsShortOfTheBodyCm, Back.Size2D() * 0.4), Avatar());
}

const TCHAR* UCataclysmMovementSkill::MovementBlinkFliesSecondsStat = TEXT("movement_blink_flies_seconds");

float UCataclysmMovementSkill::FliesForSecondsWithRows() const
{
	// ONLY A BLINK, and never below nought.
	return Params.MovementMode == ECataclysmMovementMode::Blink
		? FMath::Max(0.0f, WornRowStat(MovementBlinkFliesSecondsStat))
		: 0.0f;
}

bool UCataclysmMovementSkill::BeginTheFlight(const FVector& From, const FVector& To, float Seconds)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	FVector Way = To - From;
	Way.Z = 0.0f;
	const float WayCm = static_cast<float>(Way.Size());
	if (!Self || !World || Seconds <= 0.0f || WayCm < 1.0f)
	{
		return false;
	}

	bFlying = true;
	FlightStart = From;
	FlightAimedAt = To;
	StruckAlready.Reset();
	LastSearchedFrom = From;
	Advance = Way / WayCm;
	SpeedCmPerSecond = WayCm / Seconds;

	// "YOU ARE UNTARGETABLE", FOR THE WHOLE FLIGHT, by the call a flicker and a walked charge make. A flight cut short
	// keeps what is left of it, as theirs do.
	UCataclysmSkillEffects::ApplyUntargetable(Self, Self, Seconds);

	// "PASS THROUGH ENEMIES", FOR THE WHOLE FLIGHT: undone when it lands, and on every other way out (`EndAbility`).
	PassingThroughFrom = From;
	PassThroughEnemies(true);

	// MOVED BY THE ENGINE, as a walked charge is (`BeginAdvance` has the reasons): a root motion force in `Override` mode,
	// at the speed that covers the way in the stated seconds, stopping dead at the end. A wall still stops it.
	if (UAbilityTask_ApplyRootMotionConstantForce* Push =
			UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
				this, FName(TEXT("CataclysmAdvance")), Advance, SpeedCmPerSecond, Seconds, /*bIsAdditive=*/false,
				/*StrengthOverTime=*/nullptr, ERootMotionFinishVelocityMode::SetVelocity,
				/*SetVelocityOnFinish=*/FVector::ZeroVector, /*ClampVelocityOnFinish=*/0.0f, /*bEnableGravity=*/false))
	{
		Push->ReadyForActivation();
	}

	// THE TIMERS A WALK USES, so `EndAbility` clears them by name on every way out.
	World->GetTimerManager().SetTimer(AdvanceTimer, this, &UCataclysmMovementSkill::FlyOneStep, SecondsPerAdvanceStep,
									  /*bLoop=*/true, /*InFirstDelay=*/SecondsPerAdvanceStep);
	World->GetTimerManager().SetTimer(StopTimer, this, &UCataclysmMovementSkill::LandTheFlight, Seconds,
									  /*bLoop=*/false);
	TurnToAsh(From, To, Seconds);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' took flight for %.2fs over %.0fcm."), *SkillName, Seconds, WayCm);
	return true;
}

void UCataclysmMovementSkill::TurnToAsh(const FVector& From, const FVector& To, float Seconds)
{
	AActor* const Self = Avatar();
	ACharacter* const Body = Cast<ACharacter>(Self);
	bFlightIsDrawn = Body && DrawsItsOwnEffects();
	if (!bFlightIsDrawn)
	{
		return;
	}
	// THE ASH FIRST, which is a copy of the body as it stands, and only then is the body hidden.
	DrawItsOwnEffects(ECataclysmVisualMoment::Leave, From, To, Self);
	HiddenForTheFlight = FCataclysmSkillBodies::Hide(*Body);
	FlightEffects = FCataclysmSkillVisuals::BeginLasting(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Carried);
	GetWorld()->GetTimerManager().SetTimer(FormsTimer, this, &UCataclysmMovementSkill::BeginToForm,
										   FMath::Max(Seconds - FormsAgainSeconds, Seconds * 0.5f), /*bLoop=*/false);
}

void UCataclysmMovementSkill::BeginToForm()
{
	ACharacter* const Body = Cast<ACharacter>(Avatar());
	const UWorld* const World = GetWorld();
	if (Body && World && bFlying)
	{
		FormingBody = FCataclysmSkillBodies::FormAgain(*Body, TypeItsEffectsAreDrawnAs(),
													   World->GetTimerManager().GetTimerRemaining(StopTimer));
	}
}

void UCataclysmMovementSkill::BeABodyAgain()
{
	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FormsTimer);
	}
	FCataclysmSkillBodies::Show(HiddenForTheFlight);
	FCataclysmSkillVisuals::EndLasting(FlightEffects);
	if (UPoseableMeshComponent* const Forming = FormingBody.Get())
	{
		Forming->DestroyComponent();
	}
	FormingBody.Reset();
}

void UCataclysmMovementSkill::FlyOneStep()
{
	AActor* Self = Avatar();
	if (!Self || !bFlying)
	{
		return;
	}
	const FVector Before = LastSearchedFrom;
	const FVector After = Self->GetActorLocation();
	LastSearchedFrom = After;

	// EACH ENEMY ON THE LINE FROM THE LAST STEP TO HERE, ONCE, as a walked charge finds what it passes
	// (`AdvanceOneStep`), as wide as the skill's own radius.
	TArray<AActor*> Crossed;
	for (AActor* One : UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Self, Before, After, ScaledRadiusCm()))
	{
		if (!StruckAlready.Contains(One))
		{
			StruckAlready.Add(One);
			Crossed.Add(One);
			DrawItsOwnEffects(ECataclysmVisualMoment::Crossed, One->GetActorLocation(), One->GetActorLocation() + Advance, One);
		}
	}
	if (!Crossed.IsEmpty())
	{
		// AT THE SKILL'S OWN PERCENT, by `ApplyHit` and not `HitTargets`: an ordinary hit with the skill's tags, so the
		// wearer's own chances scoped to the skill roll on it, and nothing of the skill's own row comes with it.
		HitWhatThePathCrossed(Crossed, PercentHitScaledGivesAnAlly(TArray<AActor*>()));
	}
}

void UCataclysmMovementSkill::LandTheFlight()
{
	UWorld* World = GetWorld();
	if (!bFlying || !IsActive())
	{
		return;
	}
	if (World)
	{
		World->GetTimerManager().ClearTimer(AdvanceTimer);
	}
	// THE LAST STRETCH, from the last step to where the flight stopped.
	FlyOneStep();
	bFlying = false;
	BeABodyAgain();

	// THE FORCE OFF, so nothing carries the caster on past the landing.
	if (const ACharacter* Walker = Cast<ACharacter>(Avatar()))
	{
		if (UCharacterMovementComponent* Moves = Walker->GetCharacterMovement())
		{
			Moves->RemoveRootMotionSource(FName(TEXT("CataclysmAdvance")));
		}
	}

	// SOLID AGAIN. The landing below steps the caster out of any body it ended inside, back along the line toward where
	// the flight began, as every Blink of the player's does.
	PassThroughEnemies(false);

	// THE BLINK LANDS: its activation again, neither committing nor paying, from `FlightStart` to here.
	bLandingFromTheFlight = true;
	ActivateAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), nullptr);
	bLandingFromTheFlight = false;
}

bool UCataclysmMovementSkill::LoosesBolts() const
{
	static const FGameplayTag Ranged =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Ranged")), /*ErrorIfNotFound=*/false);
	return Params.MovementMode == ECataclysmMovementMode::Leap && Ranged.IsValid() && SkillTags.HasTagExact(Ranged);
}

void UCataclysmMovementSkill::LooseBoltsAt(const TArray<AActor*>& Enemies)
{
	LastPartingBolts.Reset();
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}
	const FVector From = CastOrigin();
	for (AActor* Enemy : Enemies)
	{
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy))
		{
			continue;
		}
		FVector Along = Enemy->GetActorLocation() - From;
		Along.Z = 0.0f;
		const float DistanceCm = Along.Size();
		const FVector Toward = Along.GetSafeNormal();
		if (Toward.IsNearlyZero())
		{
			continue;
		}
		// PRICED, BURNING AND LAYING WHAT THE LANDING'S BLOW LAID: this skill is the firing skill, so a contact that lands
		// lays the row's `Effect` (`LayWhatALandedShotCarries`), Parting Shot's Cripple. As wide as a shot's body.
		ACataclysmProjectile* Bolt = ACataclysmProjectile::Fire(
			Self, From, From + Toward * (DistanceCm + PartingBoltReachPastCm), ACataclysmProjectile::DefaultBodyRadiusCm,
			PartingBoltSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false, ScaledDamagePercent(0.0f), SkillTags,
			Params.bBurns, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, CritChancePercent,
			LastHealthCostPercentOfMaximum, /*InFiringSkill=*/this);
		if (!Bolt)
		{
			continue;
		}
		// THAT ENEMY AND NO OTHER, turning toward it as it flies; and a bolt that never touches it strikes nobody.
		Bolt->StrikeOnly(Enemy);
		Bolt->bDetonatesWhenItStops = false;
		LastPartingBolts.Add(Bolt);
		UE_LOG(LogCataclysm, Log, TEXT("'%s' loosed a bolt at %s, %.0fcm away."), *SkillName, *GetNameSafe(Enemy),
			   DistanceCm);
	}
}

float UCataclysmMovementSkill::ReturnsWithinSeconds() const
{
	const bool bTradesWithAnEnemy =
		Params.MovementMode == ECataclysmMovementMode::Swap && Params.bSwapsWithEnemy && !bFreeRepeat;
	return Params.MovementMode == ECataclysmMovementMode::Leap || bTradesWithAnEnemy
		? FMath::Max(0.0f, WornRowStat(MovementReturnsWithinSecondsStat))
		: 0.0f;
}

bool UCataclysmMovementSkill::DriftsBack() const
{
	return Params.MovementMode == ECataclysmMovementMode::Charge && Params.Duration > 0.0f
		&& WornRowStat(MovementDriftsBackStat) > 0.0f;
}

/**
 * Pins the direction a movement skill is sent under `movement_random_direction`, in degrees from the world's X axis
 * toward its Y axis, for tests. Negative, the default, rolls for real. The same shape as `Cataclysm.CritRoll`.
 */
static TAutoConsoleVariable<float> CVarMovementDirectionRoll(
	TEXT("Cataclysm.MovementDirectionRoll"), -1.0f,
	TEXT("Pins the direction, 0-360 degrees, a random-direction enchantment sends a movement skill. Negative rolls for real."),
	ECVF_Default);

const TCHAR* UCataclysmMovementSkill::PullsToItsArrivalStat = TEXT("pulls_to_its_arrival");

float UCataclysmMovementSkill::WornRowStat(const TCHAR* RiderStat) const
{
	const AActor* Self = Avatar();
	const UCataclysmAbilitySystemComponent* Asking =
		Self ? Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)) : nullptr;
	// WITH THE SKILL'S TAGS, so a row restricted to `Slot.Movement` reaches a skill that carries the tag and no
	// other. The test `LeaveRowZoneAt` makes for the two zone stats.
	return Asking ? Asking->StatForSkill(FName(RiderStat), SkillTags, 0.0f) : 0.0f;
}

bool UCataclysmMovementSkill::ChooseTradePartner(AActor* Self, AActor*& OutPartner, FVector& OutSelfTo,
												 FVector& OutPartnerTo) const
{
	UWorld* World = Self ? Self->GetWorld() : nullptr;
	UPrimitiveComponent* SelfBody = Self ? Cast<UPrimitiveComponent>(Self->GetRootComponent()) : nullptr;
	if (!World || !SelfBody)
	{
		return false;
	}

	// AN ENEMY FOR A ROW STATING `SwapsWithEnemy=1` (the Void Dagger's Trade Places, 2026-12-22): "the enemy you point
	// at".
	const TArray<AActor*> Partners = Params.bSwapsWithEnemy
		? EnemiesNearestTheAim(Self, /*bToBeMoved=*/true)
		: UCataclysmCommand::ThingsCommandedInSightOf(Self, ScaledRangeCm());
	for (AActor* Partner : Partners)
	{
		if (FitInEachOthersPlaces(Self, Partner, OutSelfTo, OutPartnerTo))
		{
			OutPartner = Partner;
			return true;
		}
	}
	return false;
}

bool UCataclysmMovementSkill::FitInEachOthersPlaces(AActor* Self, AActor* Partner, FVector& OutSelfTo,
													FVector& OutPartnerTo)
{
	UWorld* World = Self ? Self->GetWorld() : nullptr;
	UPrimitiveComponent* SelfBody = Self ? Cast<UPrimitiveComponent>(Self->GetRootComponent()) : nullptr;
	UPrimitiveComponent* PartnerBody = Partner ? Cast<UPrimitiveComponent>(Partner->GetRootComponent()) : nullptr;
	if (!World || !SelfBody || !PartnerBody)
	{
		return false;
	}
	const FVector Here = Self->GetActorLocation();
	// EACH STANDS WHERE THE OTHER STOOD, MEASURED AT THE FEET: each body's bottom goes where the other's bottom
	// was, so two bodies of different heights each stand on the ground the other stood on. Ruled by the
	// coordinating session, 2026-11-20, after the diagnostic press of issue #2792: keeping each body's own centre
	// height put an imp traded with a player standing on the exit stairs 60 cm inside the steps, and the fit's
	// summed adjustment lifted it 120 cm, from where it dropped. Half a body is the vertical half-extent of its
	// root's collision shape: a capsule's half-height, a sphere's radius.
	const FVector There = Partner->GetActorLocation();
	const double SelfHalf = SelfBody->GetCollisionShape().GetExtent().Z;
	const double PartnerHalf = PartnerBody->GetCollisionShape().GetExtent().Z;
	FVector SelfTo(There.X, There.Y, There.Z - PartnerHalf + SelfHalf);
	FVector PartnerTo(Here.X, Here.Y, Here.Z - SelfHalf + PartnerHalf);

	// EACH LEAVES THE OTHER OUT OF ITS FIT, and what either already ignored is left as it was.
	const bool bSelfIgnoredIt = SelfBody->GetMoveIgnoreActors().Contains(Partner);
	const bool bItIgnoredSelf = PartnerBody->GetMoveIgnoreActors().Contains(Self);
	SelfBody->IgnoreActorWhenMoving(Partner, true);
	PartnerBody->IgnoreActorWhenMoving(Self, true);
	const bool bBothFit = World->FindTeleportSpot(Self, SelfTo, Self->GetActorRotation())
		&& World->FindTeleportSpot(Partner, PartnerTo, Partner->GetActorRotation());
	if (!bSelfIgnoredIt)
	{
		SelfBody->IgnoreActorWhenMoving(Partner, false);
	}
	if (!bItIgnoredSelf)
	{
		PartnerBody->IgnoreActorWhenMoving(Self, false);
	}

	if (bBothFit)
	{
		OutSelfTo = SelfTo;
		OutPartnerTo = PartnerTo;
		return true;
	}
	return false;
}

bool UCataclysmMovementSkill::RolledDirection(FVector& OutDirection) const
{
	if (WornRowStat(RandomDirectionStat) <= 0.0f)
	{
		return false;
	}

	// ANY DIRECTION ALONG THE GROUND, EACH AS LIKELY AS ANY OTHER. Measured from the world's axes and not from
	// where the player pointed: the sentence says the direction is random, so where the player pointed decides
	// nothing about it.
	const float Pinned = CVarMovementDirectionRoll.GetValueOnAnyThread();
	const float Degrees = Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 360.0f);
	const float Radians = FMath::DegreesToRadians(Degrees);
	OutDirection = FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f);
	return true;
}

const TCHAR* UCataclysmMovementSkill::PassesThroughEnemiesStat = TEXT("movement_passes_through_enemies");

bool UCataclysmMovementSkill::PassesThroughEnemies() const
{
	return PassesThroughEnemiesFor(Avatar(), SkillTags);
}

bool UCataclysmMovementSkill::PassesThroughEnemiesFor(const AActor* Mover, const FGameplayTagContainer& SkillTags)
{
	// THE SAME QUESTION `WornRowStat` ASKS, on the mover's own ability system with the skill's tags.
	const UCataclysmAbilitySystemComponent* Asking =
		Mover ? Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Mover)) : nullptr;
	return Asking && Asking->StatForSkill(FName(PassesThroughEnemiesStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmMovementSkill::PassThroughEnemies(bool bThrough)
{
	if (ACataclysmCharacterBase* Mover = Cast<ACataclysmCharacterBase>(Avatar()))
	{
		Mover->SetMovesThroughHostiles(bThrough);
	}
	bPassingThrough = bThrough;
}

void UCataclysmMovementSkill::StepOutOfEnemies(const FVector& LineStart)
{
	// THE ONE STEP OUT, shared with the library's own moves (`UCataclysmMovement::StepOutOfEnemies`).
	AActor* Mover = Avatar();
	if (Mover && UCataclysmMovement::StepOutOfEnemies(Mover, LineStart))
	{
		ArrivedAt = Mover->GetActorLocation();
	}
}

void UCataclysmMovementSkill::HitTheLineOnce(const FVector& From, const FVector& To,
											 const TArray<AActor*>& AlreadyStruck, float HalfWidthCm,
											 float PercentOfWeaponDamage)
{
	// AS WIDE AS THE SKILL'S OWN RADIUS, unless the caller names a width: a plough's path is narrower than its
	// shockwave (`PloughPathHalfWidthCm`).
	const float WidthCm = HalfWidthCm >= 0.0f ? HalfWidthCm : ScaledRadiusCm();
	TArray<AActor*> Crossed;
	for (AActor* OnTheLine : UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Avatar(), From, To, WidthCm))
	{
		if (!AlreadyStruck.Contains(OnTheLine))
		{
			Crossed.Add(OnTheLine);
		}
	}
	// AT THE SKILL'S OWN PERCENT: what its own hit gives a target, with nothing consumed. UNLESS THE CALLER NAMES ONE, as
	// Pale Vault's fissure does ("100% weapon damage").
	HitWhatThePathCrossed(Crossed, PercentOfWeaponDamage >= 0.0f ? PercentOfWeaponDamage
																   : PercentHitScaledGivesAnAlly(TArray<AActor*>()));
}

void UCataclysmMovementSkill::HitWhatThePathCrossed(const TArray<AActor*>& Crossed, float PercentOverride)
{
	AActor* Self = Avatar();
	const float Percent = (Self && !Crossed.IsEmpty())
		? (PercentOverride >= 0.0f ? PercentOverride : WornRowStat(PathDamagePercentStat))
		: 0.0f;
	if (Percent <= 0.0f)
	{
		return;
	}

	// AN ORDINARY HIT OF THE WEARER'S WITH THE SKILL'S TAGS, at the row's per cent of weapon damage. Ruled
	// 2026-10-07. It is dealt by `ApplyHit` and not by `HitTargets`, so it carries none of what the skill's own
	// row states: no burn, no shove, no stun, no forced movement. It names the skill, and takes the skill's own
	// critical strike chance where the skill states one.
	FCataclysmHitDelivery PathDelivery;
	PathDelivery.CritChancePercent = CritChancePercent;
	PathDelivery.Skill = this;
	PathDelivery.UseNumber = UseNumber; // D1-1: this use's blow.
	for (AActor* OnThePath : Crossed)
	{
		// The skill's own blow came first and may have killed it.
		if (IsValid(OnThePath) && !UCataclysmSkillEffects::IsDead(OnThePath))
		{
			UCataclysmSkillEffects::ApplyHit(Self, OnThePath, Percent, SkillTags, PathDelivery);
		}
	}
}

void UCataclysmMovementSkill::LayTheRowsEffectsOn(const TArray<AActor*>& Struck)
{
	// A ROW THAT LEAVES GROUND OF ITS OWN LAYS ITS EFFECT THROUGH THAT GROUND, as Foul Wake has since 2026-09-02. See the
	// header: a judgement of 2026-11-24, issue #2885.
	if (Params.Effect.IsEmpty() || Params.LeavesGround())
	{
		return;
	}

	// ON WHAT THE BLOW LANDED ON, as `UCataclysmStrikeSkill::SwingOnce` lays a Strike's: an evaded blow carries nothing
	// (#1156), and a move dealing no damage still curses, because `BlowLandedOn` answers yes for a target no blow was
	// sent at.
	for (AActor* Target : Struck)
	{
		if (IsValid(Target) && BlowLandedOn(Target))
		{
			ApplyNamedEffectsTo(Target);
		}
	}
}

void UCataclysmMovementSkill::DetonateWhereItArrived(const FVector& Start, const FVector& End)
{
	// ASKED OF EVERY MOVE since the finishing of the Death Cataclysm (2026-11-26): `DetonateOwnMinionsWhere` asks the
	// row's key, or Lit Fuse, around the minions.
	// MODE BY MODE, THE SEARCH `ActivateAbility` MADE FOR THE ENEMIES, so a minion is exploded exactly where an enemy
	// standing in its place would have been struck.
	const float Reach = ScaledRadiusCm();
	switch (Params.MovementMode)
	{
	case ECataclysmMovementMode::Charge:
		DetonateOwnMinionsAlong(Start, End, Reach);
		break;

	case ECataclysmMovementMode::Swap:
	case ECataclysmMovementMode::Blink:
	{
		// BOTH ENDS, COUNTED ONCE: `MinionsDetonated` is the last call's, so it is added up here.
		//
		// AND ONE GROUP OF DETONATIONS FOR BOTH ENDS (`DetonationsStruck`, the shotgun stat ruled 2026-12-05): the move
		// detonates both at its arrival, in one call, so an enemy caught by blasts at both ends is struck by the first.
		TGuardValue<TSharedPtr<FCataclysmStruckOnce>> BothEndsOneGroup(DetonationsStruck, NewGroupRecord());
		const int32 AtStart = DetonateOwnMinionsAround(Start, Reach);
		const int32 AtEnd = DetonateOwnMinionsAround(End, Reach);
		MinionsDetonated = AtStart + AtEnd;
		break;
	}

	case ECataclysmMovementMode::Recall:
	case ECataclysmMovementMode::Leap:
	default:
		DetonateOwnMinionsAround(End, Reach);
		break;
	}
}

void UCataclysmMovementSkill::HitScaledAsACharge(const TArray<AActor*>& Targets,
												 const TArray<AActor*>& Consumed,
												 float ChargedCm,
												 const TArray<AActor*>& Allies)
{
	// WHAT THEY HELD IS PUT BACK RATHER THAN -1 WRITTEN, so a blow of this
	// skill that began inside another of its own blows cannot leave the outer
	// one telling its later targets nothing.
	const float MetresHeld = BlowMetresCharged;
	const float RangeHeld = BlowChargeRangeMetres;

	// METRES, because the delivery and the conditions hold metres and the
	// engine keeps centimetres.
	BlowMetresCharged = FMath::Max(0.0f, ChargedCm) / 100.0f;
	BlowChargeRangeMetres = ScaledRangeCm() / 100.0f;

	// AND THE ALLIES ON THE LINE, told the same metres, for their share. Ruled 2026-10-15. None from a walked charge.
	HitScaledSharingWithAllies(Targets, Consumed, Allies);

	BlowMetresCharged = MetresHeld;
	BlowChargeRangeMetres = RangeHeld;
}

void UCataclysmMovementSkill::HitAlongThePath(const FVector& From, const FVector& To)
{
	// ONLY A CHARGE HAS A PATH. "A run along the ground, hitting everything on the way" is the charge; a leap
	// touches nothing under its arc and a blink, a return and a trade nothing between their ends.
	if (Params.MovementMode != ECataclysmMovementMode::Charge || WornRowStat(PathDamagePercentStat) <= 0.0f)
	{
		return;
	}

	// THE HALF-WIDTH THE CHARGE'S OWN BLOW USES, and every enemy on the line: the sentence says "all enemies", so
	// the row's hit is not held to the skill's `MaxTargets`. From where it began to where it actually stopped.
	HitWhatThePathCrossed(UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Avatar(), From, To, ScaledRadiusCm()));
}

void UCataclysmMovementSkill::ExplodeAtBothEnds(const FVector& Began, const FVector& Ended)
{
	AActor* Self = Avatar();
	if (!Self || WornRowStat(ExplodesAtBothEndsStat) <= 0.0f)
	{
		return;
	}

	// A TENTH OF THE SKILL'S OWN HIT, the share a row's zone deals a sweep. Ruled 2026-10-07. The skill's own per
	// cent is read as `LeaveZoneAlong` reads it, so a skill in a slot whose damage is nought explodes for nothing:
	// `ApplyHit` deals no blow at a per cent of nought.
	const float Percent = GetDamagePercent() * EndExplosionPercentOfTheHit / 100.0f;

	// AREA DAMAGE, because each explosion sweeps a circle and strikes whatever is inside: it cannot be evaded and
	// can be blocked. It can critically strike, as any hit of the skill can. It carries what the use spent from
	// next-use charges, as the skill's own hit and a row's zone do, so it stays a tenth of that hit.
	FCataclysmHitDelivery BlastDelivery = FCataclysmHitDelivery::Area();
	BlastDelivery.CritChancePercent = CritChancePercent;
	BlastDelivery.Skill = this;
	BlastDelivery.UseNumber = UseNumber; // D1-1: this use's blow.
	BlastDelivery.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	BlastDelivery.DamageMultiplierSpent = LastNextUseMoreMultiplier;

	// TWO EXPLOSIONS AND NOT ONE MERGED SEARCH. Widened by area of effect, as a row's zone is.
	//
	// AN ENEMY WITHIN REACH OF BOTH ENDS IS STRUCK BY THE FIRST EXPLOSION ONLY, since the shotgun stat (ruled
	// 2026-12-05): the two are one group, because both go off at the same moment, in this one call, once the move has
	// arrived (`ActivateAbility` and the walked charge's end each call this once). Until that ruling such an enemy was
	// struck by each, deliberately. A skill that can shotgun (`CanShotgun`) makes no record, and each explosion strikes
	// every enemy in its reach, as before.
	const float BlastRadiusCm = EndExplosionRadiusCm * AreaOfEffectMultiplier();
	const TSharedPtr<FCataclysmStruckOnce> BothEnds = NewGroupRecord();
	const FVector Ends[] = {Began, Ended};
	for (const FVector& BlastAt : Ends)
	{
		FCataclysmSkillVisuals::PlayForAnyStrike(Self, ECataclysmVisualMoment::Blast, BlastAt, BlastAt, BlastRadiusCm, nullptr,
												 TypeItsEffectsAreDrawnAs());
		for (AActor* InTheBlast : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, BlastAt, BlastRadiusCm))
		{
			if (!FCataclysmStruckOnce::MayStrike(BothEnds.Get(), InTheBlast))
			{
				continue;
			}
			if (UCataclysmSkillEffects::ApplyHit(Self, InTheBlast, Percent, SkillTags, BlastDelivery) > 0.0f)
			{
				FCataclysmStruckOnce::NoteStruck(BothEnds.Get(), InTheBlast);
				if (DrawsItsOwnEffects())
				{
					FCataclysmSkillVisuals::PlayForAnyStrike(Self, ECataclysmVisualMoment::StruckAgain, InTheBlast->GetActorLocation(), BlastAt,
															 0.0f, InTheBlast, TypeItsEffectsAreDrawnAs());
				}
			}
		}
	}
}

void UCataclysmMovementSkill::PullNearbyToWhereItArrived()
{
	AActor* Self = Avatar();
	if (!Self || WornRowStat(PullsNearbyOnArrivalStat) <= 0.0f)
	{
		return;
	}

	const FVector Here = Self->GetActorLocation();
	// A CIRCLE IN WHICH AN ENCHANTMENT MOVES EVERYONE AT ONCE, so it grows with area of effect (ruled 2026-12-23), and is drawn as wide.
	const float ReachCm = FCataclysmRowAreas::GrownCm(FName(PullsNearbyOnArrivalStat), PullReachCm, *this);
	const TArray<AActor*> Nearby = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Here, ReachCm);
	FCataclysmSkillVisuals::PlayForADevice(Self, ECataclysmVisualMoment::DevicePulls, Here, Here, ReachCm, 1.0f, nullptr,
										   TypeItsEffectsAreDrawnAs());
	FCataclysmPullRules Rules;
	Rules.bCatchesOthers = Nearby.Num() > 1;
	for (AActor* Near : Nearby)
	{
		// TO 1.5 METRES FROM THE USER AND NOT ONTO IT. `ApplyPull` hauls a target a stated distance toward its
		// instigator, so the distance asked for is the gap less 1.5 metres.
		//
		// ONE ALREADY NEARER THAN THAT IS NOT MOVED. It must not reach `ApplyPull` at all: a distance of nought
		// or less means the whole way there.
		// IT COUNTS AS MOVED FOR THE SINGULARITY'S TREE, as one standing at the end of any pull does (2026-12-21).
		const float GapCm = static_cast<float>(FVector::Dist2D(Near->GetActorLocation(), Here));
		if (GapCm <= PullStandsAtCm)
		{
			UCataclysmSkillEffects::NoteEnemyAlreadyThere(Self, Near);
			continue;
		}

		// EVERYTHING A PULL IN THIS GAME DOES, AND NO DAMAGE. A target immune to displacement is not moved; its
		// crowd control resistance shortens the haul; a second displacement inside five seconds moves it half
		// as far; and a pull that landed leaves it staggered for a second.
		PullAndShowIt(Self, Near, Here, GapCm - PullStandsAtCm, Rules);
	}
}

FVector UCataclysmMovementSkill::BackwardDestination(const FVector& Start, const FVector& Aimed, float RangeCm,
													 const FVector& Facing)
{
	FVector Away = FVector(Start.X - Aimed.X, Start.Y - Aimed.Y, 0.0f);
	if (Away.IsNearlyZero())
	{
		Away = -FVector(Facing.X, Facing.Y, 0.0f);
	}
	return Start + Away.GetSafeNormal() * FMath::Max(0.0f, RangeCm);
}

const TCHAR* UCataclysmMovementSkill::MovementGoesToAimWithoutTargetStat = TEXT("movement_goes_to_aim_without_target");

const TCHAR* UCataclysmMovementSkill::MovementForwardThroughEnemiesStat = TEXT("movement_forward_through_enemies");

bool UCataclysmMovementSkill::GoesForwardThroughEnemiesFor(const AActor* Mover, const FGameplayTagContainer& SkillTags)
{
	// THE SAME QUESTION `PassesThroughEnemiesFor` ASKS, on the mover's own ability system with the skill's tags.
	const UCataclysmAbilitySystemComponent* Asking =
		Mover ? Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Mover)) : nullptr;
	return Asking && Asking->StatForSkill(FName(MovementForwardThroughEnemiesStat), SkillTags, 0.0f) > 0.0f;
}

const TCHAR* UCataclysmMovementSkill::MovementMarkAtAimMetresStat = TEXT("movement_mark_at_aim_metres");

ACataclysmRecallMarker* UCataclysmMovementSkill::DrawnMark() const
{
	return DrawnMarkActor.Get();
}

float UCataclysmMovementSkill::MarkAtAimWithRowsCm() const
{
	// ASKED AS `UCataclysmProjectileSkill::ReturnDamagePercentWithRows` ASKS, with the skill's tags.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Metres = Mine ? Mine->StatForSkill(FName(MovementMarkAtAimMetresStat), SkillTags, 0.0f) : 0.0f;
	return FMath::Max(0.0f, Metres) * 100.0f;
}

void UCataclysmMovementSkill::LeaveMarkAt(const FVector& At)
{
	AActor* Marker = Avatar();
	const UWorld* World = GetWorld();
	if (!Marker || !World)
	{
		return;
	}
	MarkedAt = At;

	// LENGTHENED BY `skill_duration`, issue #1833, as every duration a
	// skill sets is.
	const float Window = Params.EffectDuration * OwnDurationMultiplier(/*bIsBuff=*/false);
	MarkExpiresAt = World->GetTimeSeconds() + Window;

	// AND DRAWN THERE, for the mark's window, with or without the row: ruled by the coordinating session
	// 2026-12-12, since nothing showed a mark before. ON THE FLOOR UNDER IT: the mark is held at the height of
	// the middle of the character who left it.
	if (ACataclysmRecallMarker* Old = DrawnMarkActor.Get())
	{
		Old->Destroy();
	}
	const ACharacter* Body = Cast<ACharacter>(Marker);
	const float FloorBelowCm = Body && Body->GetCapsuleComponent()
		? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: 0.0f;
	DrawnMarkActor = ACataclysmRecallMarker::DrawAt(GetWorld(), Marker, MarkedAt, FloorBelowCm, Window);

	// A SKILL WITH LOOKS OF ITS OWN LEAVES A BURNING IMAGE OF ITS USER AND NO DISC, 2026-12-22, in the pose it has now.
	if (ACataclysmRecallMarker* const Mark = DrawnMarkActor.Get(); Mark && Body && DrawsItsOwnEffects())
	{
		if (FCataclysmSkillBodies::StandIn(*Mark, *Body, TypeItsEffectsAreDrawnAs()) && Mark->Disc)
		{
			Mark->Disc->SetVisibility(false);
		}
		FCataclysmSkillVisuals::BeginLasting(Mark, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Mark);
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' left a mark, good for %.1f seconds."),
		*SkillName, Window);
}

const TCHAR* UCataclysmMovementSkill::MovementReturnLeavesAMarkStat = TEXT("movement_return_leaves_a_mark");

bool UCataclysmMovementSkill::ReturnLeavesAMark() const
{
	return Params.MovementMode == ECataclysmMovementMode::Recall && WornRowStat(MovementReturnLeavesAMarkStat) > 0.0f;
}

const TCHAR* UCataclysmMovementSkill::MovementReturnCarriesMetresStat = TEXT("movement_return_carries_metres");

float UCataclysmMovementSkill::ReturnCarriesCm() const
{
	return Params.MovementMode == ECataclysmMovementMode::Recall
		? FCataclysmRowAreas::GrownCm(FName(MovementReturnCarriesMetresStat),
			FMath::Max(0.0f, WornRowStat(MovementReturnCarriesMetresStat)) * 100.0f, *this)
		: 0.0f;
}

const TCHAR* UCataclysmMovementSkill::MovementLeapCarriesMetresStat = TEXT("movement_leap_carries_metres");

float UCataclysmMovementSkill::LeapCarriesCm() const
{
	return Params.MovementMode == ECataclysmMovementMode::Leap
		? FCataclysmRowAreas::GrownCm(FName(MovementLeapCarriesMetresStat),
			FMath::Max(0.0f, WornRowStat(MovementLeapCarriesMetresStat)) * 100.0f, *this)
		: 0.0f;
}

bool UCataclysmMovementSkill::RadiusIsAnAreaWithoutItsTag() const
{
	return Params.MovementMode == ECataclysmMovementMode::Leap && Params.MaxTargets != 1
		&& WornRowStat(TEXT("shape_mode_leap")) > 0.0f;
}

bool UCataclysmMovementSkill::StaysWhereARowPutIt(const AActor* Target) const
{
	// "IT DOES NOT DRAG THEM", whoever was moved and whoever was not (`BlinkChangesTheTwoPlacesStat`).
	if (ChangesTheTwoPlaces())
	{
		return true;
	}
	return Target && Params.MovementMode == ECataclysmMovementMode::Leap
		&& EnemiesCarried.ContainsByPredicate([Target](const TWeakObjectPtr<AActor>& Each) { return Each.Get() == Target; });
}

const TCHAR* UCataclysmMovementSkill::MovementVaultsOverMetresStat = TEXT("movement_vaults_over_metres");

float UCataclysmMovementSkill::VaultsOverCm() const
{
	return Params.MovementMode == ECataclysmMovementMode::Leap
		? FMath::Max(0.0f, WornRowStat(MovementVaultsOverMetresStat)) * 100.0f
		: 0.0f;
}

AActor* UCataclysmMovementSkill::EnemyToVaultOver(const FVector& Start) const
{
	const AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || VaultsOverCm() <= 0.0f)
	{
		return nullptr;
	}

	const FVector Aim = AimPoint();
	const float RangeCm = ScaledRangeCm();
	AActor* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Aim, VaultAimToleranceCm))
	{
		if (UCataclysmSkillEffects::IsDead(Enemy) || FVector::Dist2D(Start, Enemy->GetActorLocation()) > RangeCm)
		{
			continue;
		}
		const double Cm = FVector::Dist2D(Aim, Enemy->GetActorLocation());
		if (Cm < NearestCm)
		{
			NearestCm = Cm;
			Nearest = Enemy;
		}
	}
	return Nearest;
}

bool UCataclysmMovementSkill::CanBeRelocatedByARow(const AActor* Target)
{
	if (!IsValid(Target) || UCataclysmSkillEffects::IsDead(Target))
	{
		return false;
	}
	if (const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Target);
		Creature && Creature->IsBoss())
	{
		return false;
	}
	return !UCataclysmSkillTemplate::IsImmuneTo(Target, TEXT("Displacement"));
}

void UCataclysmMovementSkill::CarryEnemiesTo(const FVector& From, const FVector& To)
{
	EnemiesCarried.Reset();
	CarriedFrom.Reset();
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	// A RETURN'S ROW OR A LEAP'S: each answers nought for the other mode. OR THE SKILL'S OWN RADIUS, for a blink
	// stating `TakesEnemiesAlong=1` (the Void Whip's Dragged Under, 2026-12-21).
	const float ReachCm = FMath::Max3(ReturnCarriesCm(), LeapCarriesCm(),
									  Params.bTakesEnemiesAlong ? ScaledRadiusCm() : 0.0f);
	if (!Self || !World || ReachCm <= 0.0f)
	{
		return;
	}

	TArray<AActor*> Carried = UCataclysmTargeting::FindEnemiesInSphere(World, Self, From, ReachCm);
	Carried.RemoveAll([](const AActor* Enemy) { return !CanBeRelocatedByARow(Enemy); });
	if (Carried.IsEmpty())
	{
		return;
	}

	// SPREAD EVENLY ROUND THE MARK, THE FIRST ON THE SIDE AWAY FROM WHERE THEY CAME, so the first put down is not
	// between the character and where it arrives. A judgement of the building session.
	FVector Away = To - From;
	Away.Z = 0.0f;
	Away = Away.IsNearlyZero() ? Self->GetActorForwardVector().GetSafeNormal2D() : Away.GetSafeNormal();
	const UPrimitiveComponent* SelfBody = Cast<UPrimitiveComponent>(Self->GetRootComponent());
	const double SelfHalf = SelfBody ? SelfBody->GetCollisionShape().GetExtent().Z : 0.0;
	const float Step = 360.0f / Carried.Num();
	for (int32 Index = 0; Index < Carried.Num(); ++Index)
	{
		AActor* Enemy = Carried[Index];
		const UPrimitiveComponent* EnemyBody = Cast<UPrimitiveComponent>(Enemy->GetRootComponent());
		const double EnemyHalf = EnemyBody ? EnemyBody->GetCollisionShape().GetExtent().Z : 0.0;

		// ITS FEET AT THE MARK'S FLOOR, as a trade puts each body's feet where the other's were (`FitInEachOthersPlaces`).
		//
		// AND ON THE MARK'S SIDE OF EVERY WALL, since 2026-12-21: a blink often ends against one, and a spot behind it
		// can be outside the room, where nobody reaches the enemy again. The next spot round the mark is tried, an
		// eighth of a turn further each time, and an enemy for whom none will do stays where it stood.
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(CataclysmCarriedInSight), /*bInTraceComplex=*/false, Self);
		Sight.AddIgnoredActor(Enemy);
		FVector Spot = To;
		bool bFound = false;
		for (int32 Turn = 0; Turn < CarriedSpotsTried && !bFound; ++Turn)
		{
			const float Angle = Step * Index + 360.0f / CarriedSpotsTried * Turn;
			Spot = To + Away.RotateAngleAxis(Angle, FVector::UpVector) * CarriedDropCm;
			Spot.Z = To.Z - SelfHalf + EnemyHalf;
			FHitResult Wall;
			bFound = World->FindTeleportSpot(Enemy, Spot, Enemy->GetActorRotation())
				&& !World->LineTraceSingleByChannel(Wall, To, Spot, ECC_Visibility, Sight);
		}
		if (!bFound)
		{
			continue;
		}
		const FVector Was = Enemy->GetActorLocation();
		Enemy->TeleportTo(Spot, Enemy->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(Enemy, Was);
		if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy))
		{
			Creature->NoteDisplaced();
		}
		EnemiesCarried.Add(Enemy);
		CarriedFrom.Add(Was);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' carried %d of %d enemies to its mark."), *SkillName,
		   EnemiesCarried.Num(), Carried.Num());
}

const TCHAR* UCataclysmMovementSkill::BlinkChangesTheTwoPlacesStat = TEXT("blink_changes_the_two_places");

bool UCataclysmMovementSkill::ChangesTheTwoPlaces() const
{
	return Params.MovementMode == ECataclysmMovementMode::Blink && WornRowStat(BlinkChangesTheTwoPlacesStat) > 0.0f;
}

void UCataclysmMovementSkill::ChangeTheTwoPlaces(const FVector& Left, const FVector& Reached)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float ReachCm = ScaledRadiusCm();
	if (!Self || !World || ReachCm <= 0.0f || !ChangesTheTwoPlaces() || FVector::Dist2D(Left, Reached) < 100.0f)
	{
		return;
	}

	// WHO GOES WHERE, FOUND WHOLE BEFORE ANYBODY IS MOVED.
	struct FGoes
	{
		AActor* Who = nullptr;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
	};
	TArray<FGoes> Going;
	const auto Gather = [&](const FVector& Here, const FVector& There)
	{
		for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Here, ReachCm))
		{
			const ACataclysmCharacterBase* const Body = Cast<ACataclysmCharacterBase>(Each);
			if (CanBeRelocatedByARow(Each) && !(Body && Body->NothingMovesIt())
				&& FVector::DistSquared2D(Each->GetActorLocation(), Here)
					< FVector::DistSquared2D(Each->GetActorLocation(), There))
			{
				Going.Add({Each, Here, There});
			}
		}
	};
	Gather(Left, Reached);
	Gather(Reached, Left);

	int32 Changed = 0;
	for (int32 Index = 0; Index < Going.Num(); ++Index)
	{
		const FGoes& Goes = Going[Index];
		AActor* const Each = Goes.Who;
		UPrimitiveComponent* const Body = Cast<UPrimitiveComponent>(Each->GetRootComponent());

		// THOSE STILL TO GO ARE LEFT OUT OF ITS FIT: each is about to leave the room it takes.
		TArray<AActor*> LeftOut;
		for (int32 Later = Index + 1; Body && Later < Going.Num(); ++Later)
		{
			if (!Body->GetMoveIgnoreActors().Contains(Going[Later].Who))
			{
				Body->IgnoreActorWhenMoving(Going[Later].Who, true);
				LeftOut.Add(Going[Later].Who);
			}
		}

		// ITS OWN PLACE IN THE CIRCLE FIRST, THEN ROUND THE POINT, on that point's side of every wall, as `CarryEnemiesTo`.
		const FVector Was = Each->GetActorLocation();
		const FVector Out = (Was - Goes.From) * FVector(1.0, 1.0, 0.0);
		const FVector Way = Out.IsNearlyZero(1.0) ? Self->GetActorForwardVector().GetSafeNormal2D() : Out.GetSafeNormal();
		FCollisionQueryParams Sight(SCENE_QUERY_STAT(CataclysmChangedPlacesInSight), /*bInTraceComplex=*/false, Self);
		Sight.AddIgnoredActor(Each);
		FVector Spot = Was;
		bool bFound = false;
		for (int32 Turn = -1; Turn < CarriedSpotsTried && !bFound; ++Turn)
		{
			const FVector Aside =
				Turn < 0 ? Out : Way.RotateAngleAxis(360.0f / CarriedSpotsTried * Turn, FVector::UpVector) * CarriedDropCm;
			// AS HIGH ABOVE THE ONE FLOOR AS IT STOOD ABOVE THE OTHER: both points are where the same character stood.
			Spot = Goes.To + Aside;
			Spot.Z = Goes.To.Z + Was.Z - Goes.From.Z;
			FHitResult Wall;
			bFound = World->FindTeleportSpot(Each, Spot, Each->GetActorRotation())
				&& !World->LineTraceSingleByChannel(Wall, Goes.To, Spot, ECC_Visibility, Sight);
		}
		for (AActor* Later : LeftOut)
		{
			Body->IgnoreActorWhenMoving(Later, false);
		}
		if (!bFound)
		{
			continue;
		}
		Each->TeleportTo(Spot, Each->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(Each, Was);
		if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Each))
		{
			Creature->NoteDisplaced();
		}
		++Changed;
	}
	UE_LOG(LogCataclysm, Log, TEXT("'%s' changed the places of %d of %d enemies."), *SkillName, Changed, Going.Num());
}

void UCataclysmMovementSkill::PutTheCarriedBack()
{
	for (int32 Index = 0; Index < EnemiesCarried.Num() && Index < CarriedFrom.Num(); ++Index)
	{
		AActor* Enemy = EnemiesCarried[Index].Get();
		if (!IsValid(Enemy))
		{
			continue;
		}
		const FVector Was = Enemy->GetActorLocation();
		Enemy->TeleportTo(CarriedFrom[Index], Enemy->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(Enemy, Was);
		if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy))
		{
			Creature->NoteDisplaced();
		}
	}
	EnemiesCarried.Reset();
	CarriedFrom.Reset();
}

const TCHAR* UCataclysmMovementSkill::MovementSwapsWithTargetStat = TEXT("movement_swaps_with_target");

bool UCataclysmMovementSkill::SwapsWithTarget() const
{
	return RequiresCondition(TEXT("Target")) && WornRowStat(MovementSwapsWithTargetStat) > 0.0f;
}

bool UCataclysmMovementSkill::GoesToTheAimWithoutATarget(const UAbilitySystemComponent* Abilities) const
{
	const UCataclysmAbilitySystemComponent* Mine = Cast<const UCataclysmAbilitySystemComponent>(Abilities);
	return Mine && Mine->StatForSkill(FName(MovementGoesToAimWithoutTargetStat), SkillTags, 0.0f) > 0.0f;
}

FVector UCataclysmMovementSkill::ConditionalDestination(const FVector& Start) const
{
	// W12 (the War weapon skills, issue #2972): A BACKWARD BLINK goes its whole range away from the aim. UNLESS A ROW
	// LAUNCHES IT FORWARD (WAR-2HXB-M-5, 2026-12-12): then it goes where the player pointed, as the moves below do.
	// AND A LEAP A ROW SENDS BACKWARD (Parting Shot's skill enchantment, DTH-XB-M-3, 2026-12-14), the same way. See
	// `MovementLeapsBackwardStat`.
	if ((Params.bBackward || LeapsBackward()) && !GoesForwardThroughEnemiesFor(Avatar(), SkillTags))
	{
		const AActor* Facer = Avatar();
		return BackwardDestination(Start, AimPoint(), ScaledRangeCm(),
								   Facer ? Facer->GetActorForwardVector() : FVector::ForwardVector);
	}
	const bool bToBurning = RequiresCondition(TEXT("Burning"));
	const bool bToAnything = RequiresCondition(TEXT("Target"));
	if (!bToBurning && !bToAnything)
	{
		// Every other movement skill goes where the player pointed. Eight of the
		// ten Demonic movement rows take this line. A HELD CHAIN'S RUSHES EACH GO THE ROW'S METRES (DTH-FST-M-1).
		return AimedPointWithin(RushesWhileHeld() > 1 ? RushCm() : ScaledRangeCm());
	}

	// AT THE ENEMY'S FEET AND NOT INSIDE IT. `SetActorLocation` sweeps, so
	// aiming at the creature itself stops the caster against its collision
	// short of where the row says it arrives. This is the same point the
	// creature is standing on, which is what "haul yourself to it" means.
	if (const AActor* Candidate = RequiredEnemyFrom(Start))
	{
		return FVector(Candidate->GetActorLocation().X,
					   Candidate->GetActorLocation().Y, Start.Z);
	}

	return AimedPointWithin(ScaledRangeCm());
}

AActor* UCataclysmMovementSkill::EnemyHookedFrom(const FVector& Start) const
{
	const AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}
	// A CURSOR ON AN ENEMY AIMS AT THAT ENEMY'S OWN PLACE (`ACataclysmPlayerController::AimPointUnderCursor`), so the enemy
	// aimed at is the one whose body holds the point, the nearest to it when two do.
	const FVector Aim = AimPoint();
	for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Aim, Params.StunRadiusCm))
	{
		const float Body = UCataclysmTargeting::BodyRadiusOf(Near);
		const FVector At = Near->GetActorLocation();
		if (FVector::Dist2D(At, Aim) <= Body && FVector::Dist2D(At, Start) - Body <= ScaledRangeCm()
			&& UCataclysmMovement::CanSee(Self, Near))
		{
			return Near;
		}
	}
	return nullptr;
}

AActor* UCataclysmMovementSkill::RequiredEnemyFrom(const FVector& Start) const
{
	const bool bToBurning = RequiresCondition(TEXT("Burning"));
	const AActor* Self = Avatar();
	if (!Self || (!bToBurning && !RequiresCondition(TEXT("Target"))))
	{
		return nullptr;
	}

	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	for (AActor* Candidate : UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, Start, RequirementReachCm()))
	{
		if (bToBurning && Burn.IsValid()
			&& !UCataclysmSkillEffects::HasTag(Candidate, Burn))
		{
			continue;
		}
		// THE GAME CHOOSES THIS ENEMY AND NOT THE PLAYER, SO ONE BEHIND A WALL IS PASSED OVER, as a flicker and Shadow
		// Step pass it over. `RequirementsAreMet` asks the same before the cast is paid for. 2026-12-22.
		if (!UCataclysmMovement::CanSee(Self, Candidate))
		{
			continue;
		}
		return Candidate;
	}
	return nullptr;
}

void UCataclysmMovementSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// A MOVE A LETHAL HIT MAKES IS NOT ONE THE PLAYER CHOSE, so its end is asked where it may be. See `EndAbility`.
	const UCataclysmAbilitySystemComponent* Hit = Cast<const UCataclysmAbilitySystemComponent>(
		ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
	if (Avatar() && Hit && Hit->IsUltimateUsedForALethalHit())
	{
		UsedForALethalHitFrom = Avatar()->GetActorLocation();
	}

	// A HELD LEAP SINKS FIRST AND COMMITS NOTHING, like the first press of a recall below: Barrow Leap's skill
	// enchantment (DTH-GS-M-4, 2026-12-13). The cost is paid and the cooldown starts at the burst (Q15), which runs this
	// function again with `bBurstingFromTheSink` set. The engine checked the cost and the cooldown before this press
	// reached here, and nothing is spent while sunk, since no other skill can be used.
	if (!bBurstingFromTheSink && !bLandingFromTheFlight && HeldSinkSeconds() > 0.0f)
	{
		BeginTheSink();
		return;
	}

	// THE FIRST PRESS OF A RECALL LEAVES A MARK AND COSTS NOTHING, WHICH IS THE
	// ONE PLACE THIS SHAPE COMMITS LATE. The Dagger's Echo: "leave a burning
	// after-image where you stand. For 8 seconds you may return to it from
	// anywhere within 14 meters; the image bursts as you arrive."
	//
	// THE SKILL IS TWO PRESSES AND ONLY THE SECOND ONE DOES ANYTHING. Leaving a
	// mark moves nobody, damages nobody and burns nothing; the return is the
	// whole of what the row describes. So the mana and the cooldown are charged
	// then, and this branch runs before `CommitAndBegin`.
	//
	// IT HAD TO BE THIS WAY ROUND RATHER THAN THE OBVIOUS ONE. Charging on the
	// first press starts the Special slot's five second cooldown, and the mark
	// lasts eight, so the row's "for 8 seconds you may return to it" would have
	// been three -- and the player would have paid for a skill that had not
	// happened yet.
	//
	// A SECOND FIRST-PRESS SIMPLY MOVES THE MARK, because a mark is not an object
	// and holding two of them would need a rule about which one a return takes.
	// Nothing is spent, so nothing is lost by moving it.
	if (Params.MovementMode == ECataclysmMovementMode::Recall)
	{
		AActor* Marker = Avatar();
		const UWorld* World = GetWorld();
		if (!Marker || !World || Params.EffectDuration <= 0.0f)
		{
			// A Recall row stating no window cannot be returned to, so refusing
			// here is better than leaving a mark that never expires.
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}

		if (!HasMark())
		{
			// WHERE THE CHARACTER STANDS, OR THE AIMED POINT UP TO A ROW'S METRES AWAY: Echo's skill enchantment,
			// DEM-DAG-S-4, 2026-12-12. See `MovementMarkAtAimMetresStat`.
			const float AtAimCm = MarkAtAimWithRowsCm();
			LeaveMarkAt(AtAimCm > 0.0f ? AimedPointWithin(AtAimCm) : Marker->GetActorLocation());
			// ASH FLIES TO AN IMAGE THAT STANDS SOMEWHERE ELSE, so it is seen whose it is.
			if (FVector::Dist2D(Marker->GetActorLocation(), MarkedAt) > StopsShortOfTheBodyCm)
			{
				DrawItsOwnEffects(ECataclysmVisualMoment::Step, Marker->GetActorLocation(), MarkedAt, Marker);
			}
			// AND THE BODY MOVES AS IT IS LEFT (2026-12-22). Every other use begins to move in `CommitAndBegin`, which this
			// press never reaches. Not while another skill is in use, whose clip this one would cut short.
			const UCataclysmAbilitySystemComponent* const Marking =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
			if (!Marking || !Marking->AnotherSkillIsInUse(Handle))
			{
				MakeItsOwnMovement(ECataclysmMovementPart::Start);
			}

			EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
			return;
		}

		// AND THE RETURN HAS A RANGE, WHICH THE ROW STATES AND WHICH IS EASY TO
		// MISS BECAUSE THE FIRST PRESS DOES NOT USE IT. Echo reads "for 8 seconds
		// you may return to it FROM ANYWHERE WITHIN 14 METERS", so the fourteen
		// is a limit on the return and on nothing else. Without this the mark
		// could be reached from the far side of the level.
		//
		// REFUSED RATHER THAN CLAMPED, and the mark is kept. Walking too far and
		// pressing again is the player getting the distance wrong, not asking to
		// throw the mark away; a clamp would drop them somewhere they did not
		// mark, which is worse than not moving.
		//
		// BEFORE `CommitAndBegin`, SO A REFUSED RETURN COSTS NOTHING. That is the
		// same order `CanActivateAbility` uses for the conditions in the
		// `Requires` column: a skill whose condition fails spends no mana and
		// starts no cooldown.
		//
		// ALONG THE GROUND, so standing on a ledge above the mark does not put it
		// out of reach.
		FVector Apart = MarkedAt - Marker->GetActorLocation();
		Apart.Z = 0.0f;
		if (Params.RangeCm > 0.0f && Apart.Size() > ScaledRangeCm())
		{
			UE_LOG(LogCataclysm, Verbose,
				TEXT("'%s' is %.0fcm from its mark and may return from %.0fcm, "
					 "so the mark was kept and nothing was spent."),
				*SkillName, Apart.Size(), ScaledRangeCm());

			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}
	}

	// A TRADE CHOOSES WHO IT TRADES WITH BEFORE IT IS PAID FOR, for the reason a refused return above costs
	// nothing. `CanActivateAbility` has already asked whether the character commands anything it can see within
	// range; this also asks whether the two FIT in each other's places, which needs both bodies and is asked once,
	// here. Issue #2792.
	AActor* TradePartner = nullptr;
	FVector TradeSelfTo = FVector::ZeroVector;
	FVector TradePartnerTo = FVector::ZeroVector;
	if (Params.MovementMode == ECataclysmMovementMode::Swap
		&& !ChooseTradePartner(Avatar(), TradePartner, TradeSelfTo, TradePartnerTo))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' has nothing it can see within %.0fcm that fits in its place, so there was nothing "
				 "to trade places with and nothing was spent."),
			*SkillName, ScaledRangeCm());

		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// AND THE ENEMY TO STEP INTO IS CHOSEN BEFORE THE COST TOO (Under Its Skin, 2026-12-22): the nearest to the aim.
	AActor* Host = nullptr;
	if (Params.MovementMode == ECataclysmMovementMode::Inside)
	{
		const TArray<AActor*> Hosts = EnemiesNearestTheAim(Avatar(), /*bToBeMoved=*/false);
		if (Hosts.IsEmpty())
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}
		Host = Hosts[0];
	}

	// A HELD CHAIN'S LATER RUSHES ARE THE SAME USE (DTH-FST-M-1, 2026-12-14): committed and paid once, at the press.
	// AND SO IS THE BLINK THAT ENDS A STAY UNDER THE FLOOR (Dragged Under, 2026-12-23).
	if (!bRushingAgain && !bLandingFromTheFlight && !bComingUp)
	{
		if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
		{
			return;
		}
		// PAID FOR, SO ITS END WILL BE A MOVEMENT SKILL'S END (the Death trees' slice C6b2, 2026-11-25). See `EndAbility`.
		bPaidForThisUse = true;
		RushesMade = 0;
		bRushKeyHeld = RushesWhileHeld() > 1;
		StepsOnMade = 0;
		if (GoUnder())
		{
			return;
		}
	}

	// AND NO DEPARTURE TRAP YET, for this use (slice WS3's shared piece A). See `DepartureTrapLeft`.
	DepartureTrapLeft = nullptr;
	TrapsLeftBesidePassed.Reset();

	AActor* Self = Avatar();
	if (!Self)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// A FLIGHT'S LANDING BEGINS WHERE THE FLIGHT DID (DEM-DAG-M-5, 2026-12-14), so the blink's own blow and ground at the
	// point it left are where the caster left. See `MovementBlinkFliesSecondsStat`.
	const FVector Start = bLandingFromTheFlight ? FlightStart : Self->GetActorLocation();

	// A FLICKER DOES NOT ARRIVE ONCE, SO IT LEAVES THIS FUNCTION EARLY. The
	// Dagger's Everywhere at Once: "for 4 seconds you are nowhere long enough to
	// be hit. You flicker between every enemy within 10 meters, striking each
	// from behind as you arrive."
	//
	// A STAY INSIDE AN ENEMY LEAVES HERE TOO: its blows come when the character comes out (`ComeOut`).
	if (Params.MovementMode == ECataclysmMovementMode::Inside)
	{
		StepInside(Host);
		return;
	}

	// EVERYTHING BELOW THIS ASSUMES ONE DEPARTURE AND ONE ARRIVAL -- one search,
	// one `SetActorLocation`, one patch of ground -- and a repeat is none of
	// those things. Threading it through the same body would mean a condition on
	// every one of them.
	// AND A FLICKER TWO ROWS CHAIN STEPS FROM ENEMY TO ENEMY INSTEAD OF CIRCLING: Veilstep's skill enchantment,
	// DTH-DAG-M-6, accepted 2026-12-13. See `FlickerChainReachMetresStat`.
	if (ChainsFromEnemyToEnemy())
	{
		BeginTheChain(Start);
		return;
	}

	if (Params.MovementMode == ECataclysmMovementMode::Flicker)
	{
		// THE CIRCUIT IS FIXED HERE, and searched again only when nobody in it is
		// left to strike (`GatherAFreshCircle`). A search at every arrival would
		// be centred somewhere new every time, because each arrival moves the
		// caster.
		FlickerCircuit.Reset();
		for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(
				GetWorld(), Self, Start, ScaledRangeCm(), Params.MaxTargets))
		{
			FlickerCircuit.Add(Enemy);
		}

		NextInCircuit = 0;
		Arrivals = 0;
		BroughtThisRound.Reset();
		LastBroughtMinion.Reset();
		MinionsBrought = 0;
		EnemiesHit = FlickerCircuit.Num();
		ArrivedAt = Start;
		// AND WHERE THE RUN BEGAN, which an aimed arrival is kept within reach of (DEM-DAG-U-1, 2026-12-19).
		FlickerBeganAt = Start;
		bLastArrivalChoseByAim = false;

		// RESET ON EVERY CAST, as the self buff's kill tally is: one instance stands for every use of the skill. Issue
		// #2885, N10: how long this dance runs in all, how many deaths it has heard of, and how many fresh circles it
		// has gathered.
		FlickerSecondsInAll = Params.Duration;
		DeathsDuringTheFlicker = 0;
		FreshCirclesGathered = 0;
		bNobodyLeftToStrike = false;

		DrawItsOwnEffects(ECataclysmVisualMoment::Leave, Start, Start, Self);

		// "NOTHING CAN TOUCH YOU BETWEEN ARRIVALS", FOR THE WHOLE DURATION. It
		// is applied whether or not anything was found: the row pays for the
		// four seconds of safety as much as for the blows, and a flicker cast
		// into an empty room should not also strip the escape it was.
		if (Params.bUntargetable)
		{
			UCataclysmSkillEffects::ApplyUntargetable(Self, Self,
													  Params.Duration);
		}

		// ITS END IS SET BEFORE THE FIRST ARRIVAL (2026-12-22), because a death lengthens the dance by moving this timer
		// (`NoteADeathWhileItRuns`): until then an enemy the first arrival killed added no half second. IN A MEMBER, so
		// `EndAbility` can clear it by name. See `StopTimer`.
		const bool bRunsOn = Params.Interval > 0.0f && Params.Duration > 0.0f;
		if (UWorld* World = GetWorld(); World && bRunsOn)
		{
			World->GetTimerManager().SetTimer(
				StopTimer, this, &UCataclysmMovementSkill::FinishFlicker,
				Params.Duration, /*bLoop=*/false);
		}

		// THE FIRST ARRIVAL IS AT ONCE AND NOT AN INTERVAL IN, which is the
		// opposite of what burning ground and the aura do and the difference is
		// what the sentence describes. Those two say what happens WHILE they
		// run; this one IS its arrivals, and a third of a second of standing
		// still at the start would be a third of a second the row does not
		// mention.
		FlickerOnce();

		// A FLICKER ENDED BY ITS OWN FIRST ARRIVAL MAKES NO MORE. Ruled
		// 2026-10-08, and the same guard `UCataclysmStrikeSkill` makes before it
		// starts a spin: the arrival above lands a blow, and a blow that came
		// back on the caster may have ended this skill before it returned. The
		// timers below would then be set on a skill that is over.
		if (!IsActive())
		{
			return;
		}

		if (UWorld* World = GetWorld(); World && bRunsOn)
		{
			// MORE ARRIVALS IN THE SAME LENGTH WITH MORE ATTACK SPEED, read once here (attack speed's intervals).
			// AND TWICE AS MANY FOR A USE MADE TWICE (2026-12-23).
			SecondsBetweenArrivals = IntervalWhenMadeTwice(ScaledByAttackSpeed(Params.Interval), Params.Duration,
														   /*bOneAtOnce=*/true);
			World->GetTimerManager().SetTimer(
				FlickerTimer, this, &UCataclysmMovementSkill::FlickerOnce,
				SecondsBetweenArrivals, /*bLoop=*/true,
				/*InFirstDelay=*/SecondsBetweenArrivals);
			return;
		}

		// A row stating no interval or no duration flickers once and stops,
		// rather than running for ever.
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// A CHARGE THAT STATES A DURATION IS A WALK RATHER THAN AN ARRIVAL, AND ALSO
	// LEAVES THIS FUNCTION EARLY. The Greatsword's Inexorable: "begin an advance
	// that cannot be turned aside. You walk forward for 3 seconds ... throwing
	// aside and setting alight everything you pass through."
	//
	// A CHARGE WITHOUT A DURATION IS UNCHANGED. The Whip's Reel states
	// `Mode=Charge` and no duration, and is one move to a point that hits what
	// the line crosses. Everything below assumes that shape -- one search, one
	// `SetActorLocation`, one patch of ground -- and a walk is none of those.
	//
	// THE FIST'S CINDER RUSH USED TO BE THE SECOND SUCH ROW AND IS NOT ANY MORE,
	// AND WHY IT CHANGED IS WORTH KNOWING BEFORE WRITING ANOTHER CHARGE. Its own
	// sentence is "you are immune to crowd control DURING THE RUSH", and
	// `UCataclysmSkillTemplate::IsImmuneTo` asks the RUNNING abilities -- so with
	// no duration the ability ended in the frame it activated and the window was
	// of no length. The immunity was stated in the row and could never fire. The
	// row now states `Duration=1.1`, which is a 10 metre charge at the 9.33
	// metres a second the Greatsword's Inexorable was set to. Issue #1162.
	//
	// THE DIRECTION IS TAKEN ONCE, HERE, AND NEVER RE-READ. That is what "cannot
	// be turned aside" says, and it is also why the aimed point is read before
	// the first step rather than on each one: reading it every step would make
	// the advance follow the cursor, which is the opposite of the row.
	// AND A ROW MAY SEND THE RUSH AHEAD AS A WAVE INSTEAD OF WALKING IT: Cinder Rush's skill enchantment, DEM-FST-M-4,
	// accepted 2026-12-13. Paid for above, as the rush is; ENDED HERE, in the frame it fires, so nothing walks and no
	// other skill waits (ruled 2026-12-13).
	if (SendsAWave())
	{
		SendTheWave(Start);
		// THE USER STANDS AND PUSHES IT AWAY.
		MakeItsOwnMovement(ECataclysmMovementPart::Again);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// AND A ROW MAY THROW THE WEAPON WHERE THE LEAP WOULD LAND INSTEAD OF LEAPING: Infernal Plunge's skill enchantment,
	// DEM-GAX-M-6, accepted 2026-12-13. Paid for above, as the leap is, and ended here in the frame it throws, as the
	// wave is.
	if (ThrowsTheWeapon())
	{
		ThrowTheWeapon();
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// AND A ROW MAY THROW THE WHIP AT AN AIMED ENEMY AND HAUL IT IN, THE CASTER STAYING PUT: Reel's skill enchantment,
	// DEM-WHP-M-1, approved 2026-12-18. Paid for above, as the move is, and ended here in the frame it hauls. With no
	// enemy aimed at, the use goes on below as an ordinary Reel. ASKED AT THE PRESS ALONE: one who comes near the cursor while the user runs
	// changes nothing any more.
	if (AActor* Hauled = bLandingFromTheFlight ? nullptr : EnemyToHaulIn(Start))
	{
		HaulTheLineIn(Start, Hauled);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	if (Params.MovementMode == ECataclysmMovementMode::Charge
		&& Params.Duration > 0.0f)
	{
		BeginAdvance(Start);
		return;
	}

	// WHERE IT ARRIVES IS THE ENEMY, NOT THE CURSOR, WHEN THE ROW SAYS SO. The
	// Sword's Flashpoint reads "dart to a burning enemy up to 14 meters away"
	// and closes with "only something already alight can be reached", so the
	// destination is decided by the condition rather than by where the player is
	// pointing. `CanActivateAbility` has already refused the cast if there is no
	// such enemy, so failing to find one here means it died in between; falling
	// back to the aimed point is then better than not moving at all.
	//
	// THE AXE'S EMBERHAUL WORKS THE SAME WAY through `Requires=Target`: "bury
	// your axe in the FIRST enemy within 12 meters and haul yourself to it".
	FVector End = ConditionalDestination(Start);

	// RECOIL DASH LAUNCHED FORWARD (WAR-2HXB-M-5, 2026-12-12): asked once for the use. It sends a backward move to the
	// aim (`ConditionalDestination`, above), passes the move through enemy bodies with no line hit, and strikes a
	// blink's landing circle only. See `MovementForwardThroughEnemiesStat`.
	const bool bForwardThroughEnemies = GoesForwardThroughEnemiesFor(Self, SkillTags);
	// AND A LEAP A ROW MAKES PLOUGH (WAR-HAM-M-4, 2026-12-13): asked once for the use. It passes through enemies along
	// the ground and strikes its path once it has arrived. See `MovementPloughsStat`.
	const bool bPloughs = Ploughs();

	// AND SHADOW STEP TAKES IT BEHIND AN ENEMY AIMED AT: "Your movement skill can target any enemy within 15 metres that
	// you can see and puts you behind it" (the Death line's finishing slice E, 2026-11-26). Only a move that goes where
	// the player pointed (a leap, a blink, a charge that arrives once), as the random direction below: a move whose
	// `Requires` names its creature, a return, a trade, a flicker and a walked charge each have their own destination.
	// Aimed at no such enemy, the move is as it was: "can".
	AActor* SteppedBehind = nullptr;
	if ((Params.MovementMode == ECataclysmMovementMode::Leap || Params.MovementMode == ECataclysmMovementMode::Blink
		 || Params.MovementMode == ECataclysmMovementMode::Charge)
		&& !RequiresCondition(TEXT("Burning")) && !RequiresCondition(TEXT("Target"))
		&& ((!Params.bBackward && !LeapsBackward()) || bForwardThroughEnemies) && !bLandingFromTheFlight)
	{
		SteppedBehind = UCataclysmShadowImages::ShadowStepTarget(Self, AimPoint(), SkillTags);
		if (SteppedBehind)
		{
			End = UCataclysmMovement::SpotBehind(Self, SteppedBehind);
		}
	}

	// AND A VAULT GOES OVER THE ENEMY AIMED AT, WHEN A ROW SAYS SO (Pale Vault's skill enchantment, DTH-SPR-M-4,
	// 2026-12-14): it lands past the enemy on the line from where it began. See `MovementVaultsOverMetresStat`.
	// THE LANDING OF A LEAP THAT TOOK ITS TIME WENT OVER WHOM IT CHOSE AT THE PRESS. True at the end of a charge that took its time as well
	// (`LeapSeconds`), which vaults over nobody: everything but a blink's flight, whose character is moved as it flies.
	const bool bLandsALeap = bLandingFromTheFlight && Params.MovementMode != ECataclysmMovementMode::Blink;
	AActor* const WentOver = bLandsALeap ? VaultedOver.Get() : nullptr;
	VaultedOver.Reset();
	AActor* Vaulted = nullptr;
	if (Params.MovementMode == ECataclysmMovementMode::Leap && !SteppedBehind && !LeapsBackward())
	{
		Vaulted = bLandsALeap ? WentOver : EnemyToVaultOver(Start);
		if (Vaulted)
		{
			FVector Over = Vaulted->GetActorLocation() - Start;
			Over.Z = 0.0f;
			Over = Over.GetSafeNormal();
			if (Over.IsNearlyZero())
			{
				Over = Self->GetActorForwardVector().GetSafeNormal2D();
			}
			const FVector Past = Vaulted->GetActorLocation() + Over * VaultsOverCm();
			End = FVector(Past.X, Past.Y, Start.Z);
			VaultedOver = Vaulted;
			UE_LOG(LogCataclysm, Log, TEXT("'%s' vaults over %s."), *SkillName, *GetNameSafe(Vaulted));
		}
	}

	// AND A ROW MAY SEND IT IN A RANDOM DIRECTION INSTEAD: "Your movement abilities now move you in a random
	// direction". Ruled 2026-10-07. ONLY A MOVE THAT GOES WHERE THE PLAYER POINTED. One that travels to a creature
	// its `Requires` names takes a target and not a direction, and a return and a trade replace the end point
	// just below. THE DISTANCE IS THE ONE THE PLAYER AIMED, so only the direction is taken from them. The move
	// below still sweeps, so it stops at a wall as any other does.
	FVector RolledWay;
	if (Params.MovementMode != ECataclysmMovementMode::Recall
		&& Params.MovementMode != ECataclysmMovementMode::Swap
		&& !RequiresCondition(TEXT("Burning")) && !RequiresCondition(TEXT("Target"))
		&& !SteppedBehind && !Vaulted
		// NOT AGAIN AT A LANDING: the way was rolled at the press, and a second roll could only differ from where the body flew.
		&& !bLandingFromTheFlight && RolledDirection(RolledWay))
	{
		End = Start + RolledWay * FVector::Dist2D(Start, End);
	}

	// AND A RETURN GOES WHERE THE MARK IS, WHICH IS THE WHOLE OF WHAT SEPARATES
	// `Recall` FROM `Blink`. Both arrive somewhere and burst; a blink picks the
	// destination now, and a recall picked it on the press that left the mark.
	// Echo: "for 8 seconds you may return to it."
	//
	// THE MARK IS SPENT AS IT IS READ, so the next press of the skill leaves a
	// fresh one rather than returning to a place the character is already
	// standing in.
	if (Params.MovementMode == ECataclysmMovementMode::Recall)
	{
		End = MarkedAt;
		MarkExpiresAt = 0.0;
		// AND ITS DRAWN MARKER GOES WITH IT. 2026-12-12.
		if (ACataclysmRecallMarker* Drawn = DrawnMarkActor.Get())
		{
			Drawn->Destroy();
		}
		DrawnMarkActor.Reset();

		// AND THE ENEMIES NEAR WHERE IT LEFT GO WITH IT, WHEN A ROW SAYS SO, put round the mark before the arrival's
		// burst looks for what it strikes (Grave Return's skill enchantment, DTH-WND-M-6, 2026-12-14). See
		// `MovementReturnCarriesMetresStat`.
		CarryEnemiesTo(Start, End);

		// AND A FRESH MARK WHERE IT LEFT, WHEN A ROW SAYS SO (Grave Return's skill enchantment, DTH-WND-M-3,
		// 2026-12-14). See `MovementReturnLeavesAMarkStat`.
		if (ReturnLeavesAMark())
		{
			LeaveMarkAt(Start);
		}
	}
	else
	{
		EnemiesCarried.Reset();
	}

	// AND GRAVE SWAP, the Necromancer's Second Rite's first option: "Your movement skill can swap places with any of your
	// minions". A move aimed at one of the mover's own minions, within the skill's range, trades places with it instead of
	// going to the point; the move's own blows, ground and effects land where it arrives, as for any arrival. Aimed
	// anywhere else, it moves as it always did. Vesselstep trades already, and a return goes to its mark, so neither
	// asks. The Death line's finishing slice B (2026-11-26).
	bool bGraveSwapped = false;
	if (Params.MovementMode != ECataclysmMovementMode::Recall && Params.MovementMode != ECataclysmMovementMode::Swap
		&& !bBurstingFromTheSink && !bLandingFromTheFlight)
	{
		AActor* GraveSwapPartner = nullptr;
		FVector GraveSwapSelfTo = FVector::ZeroVector;
		FVector GraveSwapPartnerTo = FVector::ZeroVector;
		if (UCataclysmNecromancerArmy::ChooseGraveSwapPartner(Self, AimPoint(), ScaledRangeCm(), GraveSwapPartner,
															  GraveSwapSelfTo, GraveSwapPartnerTo))
		{
			const FVector GraveSwapPartnerWas = GraveSwapPartner->GetActorLocation();
			End = GraveSwapSelfTo;
			GraveSwapPartner->TeleportTo(GraveSwapPartnerTo, GraveSwapPartner->GetActorRotation(), /*bIsATest=*/false,
										  /*bNoCheck=*/true);
			UCataclysmMovement::NoteRelocatedInstantly(GraveSwapPartner, GraveSwapPartnerWas);
			SwappedWith = GraveSwapPartner;
			bGraveSwapped = true;
			UE_LOG(LogCataclysm, Log, TEXT("GRAVE SWAP: '%s' traded %s's place with %s."), *SkillName,
				   *GetNameSafe(Self), *GetNameSafe(GraveSwapPartner));
		}
	}

	// AND A TRADE GOES WHERE ONE OF THE CASTER'S OWN CREATURES IS STANDING, AND
	// SENDS IT BACK. The Staff's Vesselstep: "trade places with a creature you
	// command up to 14 meters away."
	//
	// WHICH CREATURE, AND WHERE EACH OF THE TWO STANDS, WAS DECIDED BEFORE THE CAST WAS PAID FOR, by
	// `ChooseTradePartner`: the nearest the caster commands and can see within range, for which both fit. "Up to
	// 14 meters" is the range, so anything further away is not a candidate at all.
	//
	// AN EXCHANGE, NOT TWO JOURNEYS. Issue #2792. Until 2026-11-20 each body was moved by a swept move, the creature
	// first: its capsule stopped against the caster's, 72 cm from where the caster stood, and the caster's own
	// move then started against the creature and went nowhere. So the creature landed beside the player and the
	// player stayed put, which is what the owner saw ("Vesselstep doesn't actually trade places"). Both are now
	// put in place unswept, as the random teleport puts a character: the fit was asked, and a swept move would stop
	// at whatever stands between the two points, which an exchange does not cross. A wall is not crossed either,
	// because a creature behind one is not a candidate.
	//
	// THE CREATURE IS MOVED HERE AND THE CASTER IS MOVED BELOW, where every movement mode moves it, so the enemies
	// at both ends and the ground at the point left are found before the caster arrives, as for a blink.
	//
	// EACH ONE'S FEET WHERE THE OTHER'S WERE, so each stands on the ground the other stood on whatever their
	// heights: see `ChooseTradePartner`.
	FVector PartnerWas = FVector::ZeroVector;
	if (Params.MovementMode == ECataclysmMovementMode::Swap)
	{
		// CHOSEN IN THIS FRAME, BEFORE THE COST, so only something the payment itself did could have destroyed it.
		// Then there is nobody to trade with, and nothing moves.
		if (!IsValid(TradePartner))
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}

		End = TradeSelfTo;
		PartnerWas = TradePartner->GetActorLocation();
		TradePartner->TeleportTo(TradePartnerTo, TradePartner->GetActorRotation(), /*bIsATest=*/false,
								  /*bNoCheck=*/true);

		// A TRADE IS AN INSTANT RELOCATION FOR BOTH OF THEM, so neither's walked ground counts it. Issue #2388.
		UCataclysmMovement::NoteRelocatedInstantly(TradePartner, PartnerWas);
		if (ACataclysmEnemyCharacter* Creature =
				Params.bSwapsWithEnemy ? Cast<ACataclysmEnemyCharacter>(TradePartner) : nullptr)
		{
			Creature->NoteDisplaced();
		}

		SwappedWith = TradePartner;
	}

	// AND PALE STRIDE TRADES PLACES WITH THE ENEMY IT WOULD HAVE LUNGED AT, WHEN A ROW SAYS SO (DTH-SW-M-5, 2026-12-14):
	// the enemy is put where the character stood and the character where the enemy stood, both unswept, after the fit
	// Vesselstep's trade asks (`FitInEachOthersPlaces`). The move's blow then strikes that enemy alone, below. An enemy
	// that may not be relocated, or a pair that does not fit, leaves the lunge as it was. See
	// `MovementSwapsWithTargetStat`.
	StrideSwappedWith.Reset();
	AActor* SwappedTarget = nullptr;
	if (!bGraveSwapped && !bBurstingFromTheSink && !bLandingFromTheFlight && SwapsWithTarget())
	{
		AActor* Chosen = RequiredEnemyFrom(Start);
		FVector StrideSelfTo = FVector::ZeroVector;
		FVector StrideTargetTo = FVector::ZeroVector;
		if (Chosen && CanBeRelocatedByARow(Chosen) && FitInEachOthersPlaces(Self, Chosen, StrideSelfTo, StrideTargetTo))
		{
			const FVector ChosenWas = Chosen->GetActorLocation();
			End = StrideSelfTo;
			Chosen->TeleportTo(StrideTargetTo, Chosen->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
			UCataclysmMovement::NoteRelocatedInstantly(Chosen, ChosenWas);
			if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Chosen))
			{
				Creature->NoteDisplaced();
			}
			SwappedTarget = Chosen;
			StrideSwappedWith = Chosen;
			UE_LOG(LogCataclysm, Log, TEXT("'%s' swapped %s's place with %s."), *SkillName, *GetNameSafe(Self),
				   *GetNameSafe(Chosen));
		}
	}

	// A BURST FROM THE SINK LANDS WHERE THE CHARACTER SANK (DTH-GS-M-4, 2026-12-13): no leap, and everything below is
	// the landing's own, its Cripple and its detonations included. Last, so no shadow step or rolled way moves it.
	if (bBurstingFromTheSink)
	{
		End = Start;
	}

	// AND A BLINK A ROW MAKES A FLIGHT TRAVELS THERE INSTEAD OF ARRIVING (Ashwalk's skill enchantment, DEM-DAG-M-5,
	// 2026-12-14): here, because the landing point is final, and nothing has yet been struck, laid or moved. Everything
	// below runs when the flight lands (`LandTheFlight`), from where it began to where it stopped. See
	// `MovementBlinkFliesSecondsStat`.
	//
	// AND A PLAYER'S LEAP IS SEEN TO LEAP, here for the same reasons (2026-12-23): everything below runs as it lands
	// (`LandTheLeap`), round the point it was aimed at. SO IS A CHARGE THAT ARRIVES ONCE SEEN TO RUN. See `LeapSeconds`.
	if (bLandingFromTheFlight)
	{
		End = bLandsALeap ? FlightAimedAt : Self->GetActorLocation();
	}
	else if (!SteppedBehind && !bGraveSwapped && !SwappedTarget)
	{
		// AND A HELD LEAP HANGS OVER THE POINT (Gravity Drop, 2026-12-23), and lands as a flight does. Asked before the leap that takes its
		// time, which would land and be over: the hang shows the body on its way itself.
		if (BeginTheHang(Start, End))
		{
			return;
		}
		if (BeginTheLeap(Start, End))
		{
			return;
		}
		const float FlightSeconds = FliesForSecondsWithRows();
		if (FlightSeconds > 0.0f && BeginTheFlight(Start, End, FlightSeconds))
		{
			return;
		}
	}

	// AND A LEAP CARRIES THE ENEMIES NEAR WHERE IT BEGAN TO WHERE IT LANDS, WHEN A ROW SAYS SO (Soul Herd's skill
	// enchantment, DTH-WHP-M-1, 2026-12-14), here because the landing point is final and the landing has not yet looked
	// for what it strikes. See `MovementLeapCarriesMetresStat`.
	if (Params.MovementMode == ECataclysmMovementMode::Leap)
	{
		CarryEnemiesTo(Start, End);
	}

	// WHOM THE MOVE HOOKED, for a row whose stun is only for that enemy (`StunTargets`, Whip Swing, 2026-12-23). Asked before the
	// move, since the aim is measured from where it began; whom Shadow Step went behind was aimed at as well.
	TWeakObjectPtr<AActor> Hooked;
	if (Params.StunRadiusCm > 0.0f && Params.StunTargets > 0)
	{
		Hooked = SteppedBehind ? SteppedBehind : EnemyHookedFrom(Start);
	}

	// WHO THE ARRIVAL STRIKES, on the line or round the ends from `Start` to `End`, and the allies it reaches. Asked
	// here, before the move, and again after it only when a wall stopped the move short of `End` (2026-12-21, below).
	TArray<AActor*> Targets;
	TArray<AActor*> Allies;
	const auto FindWhoIsStruck = [&]()
	{
		Targets.Reset();
		Allies.Reset();
		// AND WHOM A STUN HELD TO A RADIUS REACHES, round where the move ends: everyone there, or of a row stating
		// `StunTargets` only the enemy it hooked. See `StunReaches`.
		StunnedByThisMove.Reset();
		if (Params.StunRadiusCm > 0.0f)
		{
			for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, End, Params.StunRadiusCm))
			{
				if (Params.StunTargets <= 0 || Hooked == Near)
				{
					StunnedByThisMove.Add(Near);
				}
			}
		}
		switch (Params.MovementMode)
		{
		case ECataclysmMovementMode::Charge:
			// "Barrelling through any enemies in your path": everything on the line.
			Targets = UCataclysmTargeting::FindEnemiesInLine(
				GetWorld(), Self, Start, End, ScaledRadiusCm(), Params.MaxTargets);
			// AND WHOM IT WENT TO FIRST OF ALL, although that enemy walked on while it ran. See `ChargesAt`.
			if (AActor* const Chosen = bLandsALeap ? ChargesAt.Get() : nullptr;
				Chosen && !UCataclysmSkillEffects::IsDead(Chosen)
				&& FVector::Dist2D(Chosen->GetActorLocation(), Self->GetActorLocation()) <= ScaledRadiusCm() + MayHaveWalkedOnCm
				&& UCataclysmMovement::CanSee(Self, Chosen))
			{
				Targets.Remove(Chosen);
				Targets.Insert(Chosen, 0);
				if (Params.MaxTargets > 0 && Targets.Num() > Params.MaxTargets)
				{
					Targets.SetNum(Params.MaxTargets);
				}
			}
			break;

		case ECataclysmMovementMode::Swap:
			// "HELLFIRE ERUPTS AT BOTH ENDS OF THE TRADE, SETTING ALIGHT
			// EVERYTHING NEAR EITHER POINT." Word for word the same search a blink
			// makes, so it shares the branch rather than copying it: two circles,
			// merged, and nothing in between.
		case ECataclysmMovementMode::Blink:
			// "Enemies at the point you left and the point you arrive": both ends,
			// nothing between. Gathered from both and merged, because an enemy
			// standing between the two circles is hit by neither and one standing in
			// both must still only be hit once.
			//
			// AND ONLY WHERE IT LANDS, FOR A ROW THAT LAUNCHES IT FORWARD: "its blast goes off where you land"
			// (WAR-2HXB-M-5, 2026-12-12). The circle it left is not searched.
			if (!bForwardThroughEnemies)
			{
				Targets = UCataclysmTargeting::FindEnemiesInSphere(
					GetWorld(), Self, Start, ScaledRadiusCm());
			}
			for (AActor* Far : UCataclysmTargeting::FindEnemiesInSphere(
					GetWorld(), Self, End, ScaledRadiusCm()))
			{
				Targets.AddUnique(Far);
			}
			break;

		case ECataclysmMovementMode::Recall:
			// "THE IMAGE BURSTS AS YOU ARRIVE, SETTING ALIGHT EVERYTHING WITHIN 3
			// METERS": the arrival only, which is the same search the Leap below
			// makes. Named here rather than left to fall through, because a mode
			// reaching `default` by accident is exactly what issue #1139 was about
			// -- Recall, Flicker and Swap all silently ran the Leap code, and two of
			// those were wrong.
		case ECataclysmMovementMode::Leap:
		default:
			// "Slam down, dealing damage in a 5 meter radius on impact": where it
			// lands only. Nothing under the arc is touched.
			//
			// AND ROUND WHERE IT LEFT FOR A LEAP A ROW SENDS BACKWARD: "looses its bolt at the nearest enemy to where
			// you left" (DTH-XB-M-3, 2026-12-14). Round `Start`, wherever the leap ends.
			Targets = UCataclysmTargeting::FindEnemiesInSphere(
				GetWorld(), Self, LeapsBackward() ? Start : End, ScaledRadiusCm(), Params.MaxTargets);
			break;
		}

		// A STRIDE THAT SWAPPED STRIKES THE ENEMY IT SWAPPED WITH AND NO OTHER, where the character stood (DTH-SW-M-5,
		// 2026-12-14): "cutting and Crippling it where you stood".
		if (SwappedTarget)
		{
			Targets = {SwappedTarget};
		}
		// AND SO DOES A TRADE WITH AN ENEMY (Trade Places, 2026-12-22): "it is hit".
		else if (Params.bSwapsWithEnemy && TradePartner)
		{
			Targets = {TradePartner};
		}

		// A VAULT STRIKES THE ENEMY IT WENT OVER, whether or not the landing circle reaches it (DTH-SPR-M-4,
		// 2026-12-14).
		if (Vaulted)
		{
			Targets.AddUnique(Vaulted);
		}

		// AND EVERY ALLY INSIDE THE SAME LINE OR SPHERE, WHEN A ROW STRIKES ALLIES WITH THIS SKILL. Ruled 2026-10-15,
		// for "Your AOE skills deal 50%-75% of their damage to nearby allies as well as enemies" (R2, R3): the Charge's
		// line and the Leap's and the Recall's sphere where they land, and NO OTHER MODE, because the ruling names
		// those two sites and no point-blank skill is a blink or a trade. Found when the enemies are.
		if (AreaShareOnAlliesPercent() > 0.0f)
		{
			if (Params.MovementMode == ECataclysmMovementMode::Charge)
			{
				Allies = UCataclysmAreaShareOnAllies::AlliesInLine(GetWorld(), Self, Start, End, ScaledRadiusCm());
			}
			else if (Params.MovementMode == ECataclysmMovementMode::Leap
					 || Params.MovementMode == ECataclysmMovementMode::Recall)
			{
				Allies = UCataclysmAreaShareOnAllies::AlliesInSphere(GetWorld(), Self, End, ScaledRadiusCm());
			}
		}
	};
	FindWhoIsStruck();

	// The ground is left BEFORE the move for a blink, because Emberstep burns
	// "both points", and the point left behind stops being the caster's position
	// the moment they arrive.
	// AND A SWAP LEAVES ONE TOO, for the reason the blink does and with the same
	// wording behind it. Vesselstep: "leaving both burning for 4 seconds". The
	// point left behind stops being the caster's position the moment it arrives.
	//
	// THE TWO PATCHES OF A TRADE WHOSE GROUND FOLLOWS THE CREATURE ARE ONE CAST'S, as the patches of Earthquake's star are
	// (`LeaveGroundStarAt`): neither merges into the other, and "only one persistent AOE" ends neither. Without this the
	// patch at the arrival took the place of the one told to follow whenever the creature had stood within the patch's 3
	// metres, and commanded creatures walk about that near. An enemy in both is burned once a second between them, as by the
	// one merged patch. A use without the row lays them as it always has.
	TSharedPtr<FCataclysmOneCastsSweeps> BothEnds = LayingForOneCast;
	if (SwapGroundFollowsPartner())
	{
		BothEnds = MakeShared<FCataclysmOneCastsSweeps>();
	}
	if (Params.MovementMode == ECataclysmMovementMode::Blink
		|| Params.MovementMode == ECataclysmMovementMode::Swap)
	{
		ACataclysmGroundZone* Left = nullptr;
		{
			TGuardValue<TSharedPtr<FCataclysmOneCastsSweeps>> Laying(LayingForOneCast, BothEnds);
			Left = LeaveGroundAt(Start);
		}

		// AND IT GOES WITH THE CREATURE THAT NOW STANDS THERE, WHEN A ROW SAYS SO (DEM-STF-M-6, 2026-12-21).
		if (Left && SwapGroundFollowsPartner())
		{
			Left->FollowTheCreature(SwappedWith);
		}
	}

	// AND THE ZONE A ROW GIVES A MOVEMENT SKILL THAT STATES NO GROUND, AT THE POINT LEFT, for every mode that
	// reaches here: "your movement ability leaves a persistent AOE zone at both start and end locations". Ruled
	// 2026-10-06. Nothing for a character with no row.
	LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, Start);

	// Swept, so a leap into a wall stops at the wall rather than putting the
	// character inside it, AND NOT REFUSED FOR STARTING ON THE FLOOR, issues #2203
	// and #2505: a blink in the frame the player is placed moved 0 cm.
	const FVector SelfWas = Self->GetActorLocation();
	// HOLLOW STEP: the move passes through enemies, for the move only, and never ends inside one (the Death trees'
	// slice C6e). A Swap's teleport is not stopped by anything, so it only gains the line hit below.
	//
	// AND A CHARGE WHOSE ROW STATES `PassesThroughEnemies=1` PASSES THE SAME WAY, as a walked one already did
	// (`BeginAdvance`). The owner, 2026-12-02: "Grapple doesn't let you move past enemies, you just get stuck on the first
	// one you hit." The swept move stopped at the first enemy body on the line, while the row says it arrives where it
	// was aimed; Reel, Retch Rush and Severing Rush state it for the same reason. The line is struck as before: the
	// targets above were found along the whole line from `Start` to `End`, before the move.
	const bool bHollowStep =
		(Params.MovementMode == ECataclysmMovementMode::Charge && Params.bPassesThroughEnemies) || PassesThroughEnemies();
	// AND A MOVE A ROW LAUNCHES FORWARD THROUGH ENEMIES PASSES THE SAME WAY (WAR-2HXB-M-5, 2026-12-12), but gains no
	// line hit below: its sentence says the blast goes off where it lands, and nothing about the enemies passed.
	// AND A PLOUGH THE SAME WAY, which strikes its own path below.
	//
	// AND EVERY LEAP AND BLINK OF THE PLAYER'S SIDE THE SAME WAY, gaining no line hit: "A Leap and a Blink clear a ring
	// of bodies. A Charge does not." (the design, section XI). It was written and never built; Blood Bond's elite pinned
	// the owner in a corner on 2026-12-13. A wall still stops both, since the pass-through is for bodies only, and a move
	// ending inside a creature ends beside it along the line, as Hollow Step's does. A creature's own Leap or Blink is
	// unchanged (`UCataclysmMovement::ClearsBodies`).
	const bool bClearsBodies = (Params.MovementMode == ECataclysmMovementMode::Leap
								|| Params.MovementMode == ECataclysmMovementMode::Blink)
		&& UCataclysmMovement::ClearsBodies(Self);
	// AND A RETURN THAT CARRIED ENEMIES TO ITS MARK THE SAME WAY, so none it carried stops it short (DTH-WND-M-6,
	// 2026-12-14).
	const bool bThroughEnemies =
		bHollowStep || bForwardThroughEnemies || bPloughs || bClearsBodies || !EnemiesCarried.IsEmpty();
	// AND A GRAVE SWAP'S HALF THE SAME WAY, its fit asked by `UCataclysmNecromancerArmy::ChooseGraveSwapPartner`.
	// AND PALE STRIDE'S SWAP'S HALF, its fit asked by `FitInEachOthersPlaces` (DTH-SW-M-5, 2026-12-14).
	bool bStoppedByAWall = false;
	if (Params.MovementMode == ECataclysmMovementMode::Swap || bGraveSwapped || SwappedTarget)
	{
		// THE CASTER'S HALF OF THE EXCHANGE: unswept, and unchecked because `ChooseTradePartner` asked the fit.
		// Issue #2792.
		Self->TeleportTo(End, Self->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
	}
	else if (SteppedBehind)
	{
		// SHADOW STEP'S ARRIVAL: put behind the creature, unswept, since a sweep would stop against the creature it is
		// going round.
		UCataclysmMovement::PlaceBehind(Self, SteppedBehind);
	}
	else if (bLandsALeap)
	{
		// MOVED AT THE PRESS (`BeginTheLeap`). A PUSH IN THE AIR moved the character since, and its blow lands where it does. ALONG THE
		// GROUND ONLY: a character that has settled on ground a little higher or lower was not stopped by anything.
		bStoppedByAWall = bLeapMetAWall || FVector::Dist2D(Self->GetActorLocation(), LeapLandsAt) > 10.0;
	}
	else
	{
		if (bThroughEnemies)
		{
			PassThroughEnemies(true);
		}
		bStoppedByAWall = UCataclysmMovement::MoveWithoutSticking(Self, End - Self->GetActorLocation());
		ArrivedAt = Self->GetActorLocation();
		if (bThroughEnemies)
		{
			PassThroughEnemies(false);
			StepOutOfEnemies(Start);
		}
	}
	ArrivedAt = Self->GetActorLocation();

	// A MOVE THAT A WALL STOPPED SHORT ENDS WHERE THE CHARACTER STANDS, AND SO DOES ALL THAT ITS ARRIVAL DOES: the
	// circle a leap, a blink and a return strike, the line of a charge, the allies either reaches, the minions it
	// explodes, and the enemies a leap or a return carries. Corrected 2026-12-21, ordered by the coordinating session.
	// UNTIL THEN all of that was round the point AIMED AT, so an enemy behind the wall was struck and one beside the
	// character was not.
	//
	// ONLY THEN: the search above is made again and nothing else is touched, so a move that nothing stops strikes whom
	// it always struck, and so does one that a body stops. WHAT IS LEFT WHERE IT BEGAN STAYS THERE: a blink's first
	// circle, a backward leap's, the ground and the trap at the point left.
	if (bStoppedByAWall)
	{
		End = ArrivedAt;
		// THE ENEMIES IT CARRIED FIRST, so that the search finds them where they are put down.
		if (Params.MovementMode == ECataclysmMovementMode::Leap
			|| Params.MovementMode == ECataclysmMovementMode::Recall)
		{
			PutTheCarriedBack();
			CarryEnemiesTo(Start, End);
		}
		// A VAULT THE WALL STOPPED BEFORE ITS ENEMY WENT OVER NOBODY. A whole one lands `VaultsOverCm` past the enemy,
		// so one that ends farther from it than that, or with the wall between the two, never reached it. NOT ASKED OF A LEAP THAT ONLY
		// A PUSH MOVED: it went over its enemy, which may have walked on since.
		if (Vaulted && (!bLandsALeap || bLeapMetAWall) && (FVector::Dist2D(End, Vaulted->GetActorLocation()) > VaultsOverCm()
						|| !UCataclysmMovement::CanSee(Self, Vaulted)))
		{
			Vaulted = nullptr;
			VaultedOver.Reset();
		}
		FindWhoIsStruck();
	}

	// ITS OWN EFFECTS, once it is known where it ended: at both places and between them (2026-12-22).
	// ONLY AT THE END FOR A FLIGHT, which has drawn its beginning and its way as it flew. A CHARGE THAT RAN HAS DRAWN ITS BEGINNING ALONE.
	// AND ONE THAT COMES UP FROM UNDER THE FLOOR was seen going down as it went (`GoUnder`), and nobody saw the way.
	if (!bComingUp && (!bLandingFromTheFlight || !bFlightIsDrawn))
	{
		DrawTheDeparture(Start, ArrivedAt);
	}
	else if (Params.MovementMode == ECataclysmMovementMode::Charge)
	{
		DrawTheWay(Start, ArrivedAt);
	}
	DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, ArrivedAt, ArrivedAt, Self);
	if (Params.MovementMode == ECataclysmMovementMode::Charge && RequiresCondition(TEXT("Target")) && Targets.IsEmpty())
	{
		// NOBODY WAS THERE: it went to the aimed place, as a row lets it, and what it threw bit into that.
		const FVector Ahead = (ArrivedAt - Start).GetSafeNormal2D() * BitesAheadCm;
		DrawItsOwnEffects(ECataclysmVisualMoment::AtAPlace, ArrivedAt + Ahead, ArrivedAt + Ahead * 2.0, Self);
	}
	if (const FCataclysmGroundLookRow* const Ground = DrawsItsOwnEffects() ? ACataclysmGroundLook::RowFor(LooksAs()) : nullptr;
		Ground && Ground->WhereItStruckRadiusCm > 0.0f)
	{
		// THE FLOOR UNDER EACH IT NAILED DOWN, and no more of them than are drawn at once anyway.
		for (int32 Index = 0; Index < FMath::Min(Targets.Num(), CataclysmSkillVisualRows::StruckAtOnce); ++Index)
		{
			const FVector There = Targets[Index]->GetActorLocation();
			ACataclysmGroundLook::OpenWhereItStruck(*Self, LooksAs(), There, There, TypeItsEffectsAreDrawnAs());
		}
	}
	MakeItsOwnMovement(ECataclysmMovementPart::End);

	// AND A TRADE SAYS WHO WENT WHERE, so a playtest's log shows whether the two exchanged places. Issue #2792:
	// the owner's log held a cost line for each of 18 casts and nothing that said where anyone ended.
	if (Params.MovementMode == ECataclysmMovementMode::Swap && SwappedWith)
	{
		const FVector PartnerNow = SwappedWith->GetActorLocation();
		UE_LOG(LogCataclysm, Display,
			TEXT("%s traded places with %s: %s from (%.0f, %.0f, %.0f) to (%.0f, %.0f, %.0f), %s from (%.0f, %.0f, "
				 "%.0f) to (%.0f, %.0f, %.0f)."),
			*SkillName, *GetNameSafe(SwappedWith), *GetNameSafe(Self), SelfWas.X, SelfWas.Y, SelfWas.Z, ArrivedAt.X,
			ArrivedAt.Y, ArrivedAt.Z, *GetNameSafe(SwappedWith), PartnerWas.X, PartnerWas.Y, PartnerWas.Z,
			PartnerNow.X, PartnerNow.Y, PartnerNow.Z);
	}

	// A BLINK, A TRADE AND A RETURN ARE INSTANT RELOCATIONS; A LEAP AND A CHARGE TRAVEL, and stay counted as
	// ground moved, which is the 2026-09-12 judgement that a movement skill that travels is movement. Issue #2388.
	// AND A SHADOW STEP IS ONE, whatever the skill's mode.
	if (Params.MovementMode == ECataclysmMovementMode::Blink
		|| Params.MovementMode == ECataclysmMovementMode::Swap
		|| Params.MovementMode == ECataclysmMovementMode::Recall
		|| SteppedBehind
		|| bGraveSwapped
		|| SwappedTarget)
	{
		UCataclysmMovement::NoteRelocatedInstantly(Self, SelfWas);
	}

	// AND THE ENEMIES BESIDE THE POINT IT LEFT COME WITH IT, FOR A BLINK STATING `TakesEnemiesAlong=1` (the Void Whip's
	// Dragged Under, 2026-12-21): "Enemies beside you are taken with you." ROUND WHERE IT ARRIVED and not where it
	// aimed, so a move a wall stopped short still brings them to its user; and before the blow, which strikes them
	// there.
	if (Params.bTakesEnemiesAlong)
	{
		CarryEnemiesTo(Start, ArrivedAt);
	}
	// OR THOSE ROUND THE TWO POINTS CHANGE PLACES, WHEN A ROW SAYS SO (Fold Space, 2026-12-23).
	ChangeTheTwoPlaces(Start, ArrivedAt);

	// AND A TRAP AT THE POINT IT LEFT, WHEN THE ROW SAYS SO: the War weapon skills' shared piece A (issue #2972, slice
	// WS3), Grapple's "leaving a trip mine at your departure point". AT `Start`, where the caster stood when the use was
	// made, and NOT where it arrived. Placed now that the caster has gone, so the trap was never in the mover's way, and
	// before the arrival's blow, which it plays no part in. Its cast is the row's own small blast (`RowForALeftTrap`).
	// AND ONLY WHEN THE MOVE PASSED AN ENEMY, FOR A ROW THAT SAYS SO: the War Dagger's Vanishing Trap, "If you teleport
	// through or past an enemy" (slice WS4c, P15; ruled: an enemy within 1.5 m of the line). THE LINE IS FROM `Start` TO
	// WHERE THE CASTER ARRIVED, not where it aimed, so a move a wall stopped short asks about the path it covered. Asked
	// now, after the move and before the arrival's blow, so every enemy that stood on the path is still standing there and
	// alive. Measured as a charge's line is (`FindEnemiesInLine`), along the floor, the ends clamped.
	const bool bPassedAnEnemy = Params.DepartureTrapNeedsEnemyWithinCm <= 0.0f
		|| !UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Self, Start, ArrivedAt,
												   Params.DepartureTrapNeedsEnemyWithinCm, /*MaxTargets=*/1).IsEmpty();
	if (Params.bLeavesTrapAtDeparture && bPassedAnEnemy)
	{
		DepartureTrapLeft = LeaveTrapAt(Start);
	}

	// AND ONE BESIDE EACH ENEMY THE MOVE PASSED, WHEN A ROW SAYS SO (WAR-DAG-M-6, 2026-12-19), nearest the start first, at
	// most the row's count: the same line and the same reach the departure trap asks about, where each enemy stands now,
	// on the caster's floor. See `MovementTrapsBesidePassedEnemiesStat`.
	if (const int32 MostBeside = TrapsBesidePassedEnemies();
		MostBeside > 0 && Params.bLeavesTrapAtDeparture && Params.DepartureTrapNeedsEnemyWithinCm > 0.0f)
	{
		TArray<AActor*> Passed = UCataclysmTargeting::FindEnemiesInLine(
			GetWorld(), Self, Start, ArrivedAt, Params.DepartureTrapNeedsEnemyWithinCm, /*MaxTargets=*/0);
		Passed.Sort([&Start](const AActor& A, const AActor& B)
		{
			return FVector::DistSquared2D(A.GetActorLocation(), Start) < FVector::DistSquared2D(B.GetActorLocation(), Start);
		});
		for (AActor* Enemy : Passed)
		{
			if (TrapsLeftBesidePassed.Num() >= MostBeside)
			{
				break;
			}
			const FVector Beside(Enemy->GetActorLocation().X, Enemy->GetActorLocation().Y, Start.Z);
			if (ACataclysmMinion* Left = LeaveTrapAt(Beside))
			{
				TrapsLeftBesidePassed.Add(Left);
			}
		}
		UE_LOG(LogCataclysm, Log, TEXT("'%s' passed %d enemies and left %d traps beside them."), *SkillName,
			   Passed.Num(), TrapsLeftBesidePassed.Num());
	}

	// AND A DECOY AT THE POINT IT LEFT, FOR A BLINK WHOSE ROW SAYS SO (Foul Wake's skill enchantment, DEM-WND-M-1,
	// 2026-12-19). AFTER THE MOVE, which a pool with no room for the decoy's reserve never refuses: then no decoy is left
	// and the blink has happened (ruled 2026-12-19).
	DecoyLeft.Reset();
	if (Params.MovementMode == ECataclysmMovementMode::Blink)
	{
		if (const float DecoySeconds = DecoySecondsWithRows(); DecoySeconds > 0.0f)
		{
			DecoyLeft = LeaveTheDecoyAt(Start, DecoySeconds);
			if (!DecoyLeft.IsValid() && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Stands))
			{
				// NO ROOM FOR ONE, so what the user leaves behind sinks as without the row.
				DrawItsOwnEffects(ECataclysmVisualMoment::Leave, Start, Self->GetActorLocation(), Self);
			}
		}
	}

	// AND WHOEVER COLLAPSING STAR OR BLACK STAR PULLS FIRST, to where it strikes, once the character has arrived. The search is
	// then made again. AT BOTH ENDS OF A BLINK, which strikes both; Collapsing Star's one pull goes to where it arrived.
	if (GathersFirst() && !SwappedTarget && !(Params.bSwapsWithEnemy && TradePartner))
	{
		const bool bStrikesWhereItLeft = !LeapsBackward() && !bForwardThroughEnemies
			&& (Params.MovementMode == ECataclysmMovementMode::Blink || Params.MovementMode == ECataclysmMovementMode::Swap);
		if (LeapsBackward())
		{
			GatherBeforeTheStrike(Start);
		}
		else
		{
			const FVector WouldStrike = End;
			End = GatherBeforeTheStrike(End);
			// WHERE HEAVIEST BODY MOVED IT, the landing's look too: what is drawn below is where the user came down.
			if (FVector::DistSquared2D(WouldStrike, End) > FMath::Square(50.0))
			{
				DrawTheStrikeAt(End, ScaledRadiusCm());
			}
		}
		if (bStrikesWhereItLeft)
		{
			GatherBeforeTheStrike(Start);
		}
		FindWhoIsStruck();
	}

	// A LEAP THAT LOOSES BOLTS STRIKES NOTHING AS IT LANDS: every enemy its search found is struck by its own bolt,
	// loosed below once the landing's other work is done. See `LoosesBolts`.
	TArray<AActor*> BoltTargets;
	if (LoosesBolts())
	{
		BoltTargets = MoveTemp(Targets);
		Targets.Reset();
	}

	EnemiesHit = Targets.Num();

	// THE FIRE IS PUT OUT ON ARRIVAL, BEFORE THE BLOW. Flashpoint: "consuming
	// their fire on arrival to burst for damage in a 3 meter radius and set
	// alight everything the burst catches". The blow that follows re-lights what
	// it damages, so consuming and then hitting delivers both halves in order.
	// Inert for a movement skill that does not state `ConsumeBurn`.
	TArray<AActor*> Consumed = ConsumeBurnFrom(Targets);
	// AND A FIRE THAT WENT OUT WHILE THE CHARGE RAN COUNTS AS TAKEN: it burned as the use was paid for. See `BurnedAtThePress`.
	const int32 SeenTaken = FMath::Min(Consumed.Num(), CataclysmSkillVisualRows::StruckAtOnce);
	TArray<AActor*> WentOutBefore;
	for (const TWeakObjectPtr<AActor>& Burned : BurnedAtThePress)
	{
		if (AActor* const One = bLandsALeap ? Burned.Get() : nullptr; One && Targets.Contains(One) && !Consumed.Contains(One))
		{
			Consumed.Add(One);
			FiresTakenForTheBlow.Add(One);
			WentOutBefore.Add(One);
		}
	}
	BurnedAtThePress.Reset();
	DrawTheFireTaken(WentOutBefore, CataclysmSkillVisualRows::StruckAtOnce - SeenTaken);
	const bool bItWaited = !CheckCooldown(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), nullptr);

	// A CHARGE'S BLOW IS TOLD HOW FAR THE CHARGE WENT: from where it began to
	// where it arrived, along the ground, as a walked charge's tally is
	// measured. Ruled 2026-10-08. BY MODE AND NOT FOR EVERY MOVEMENT SKILL: a
	// leap, a blink, a return and a trade are not charges, and their blows
	// carry nothing. Where it ARRIVED and not where it aimed, so a charge
	// stopped short by a wall is paid for the ground it covered.
	//
	// AND THE ALLIES FOUND ABOVE IN THE SAME ATTACK, after the enemies, for their share. Ruled 2026-10-15.
	if (Params.MovementMode == ECataclysmMovementMode::Charge)
	{
		// ASIDE FROM THE LINE IT RAN, the owner's ruling of 2026-12-13 (`KnockAsideAlong`).
		KnockAsideAlong(Start, End);
		HitScaledAsACharge(Targets, Consumed,
						   static_cast<float>(FVector::Dist2D(Start, ArrivedAt)), Allies);
		StopKnockingAside();
	}
	else if (Vaulted && !UCataclysmSkillEffects::IsDead(Vaulted))
	{
		// AN AREA ROUND WHERE IT LANDED, for the vaulted enemy too, which can stand past its edge.
		FCataclysmAreaStrike LandedHere(*this, AreaFor(End, ScaledRadiusCm()));
		// THE VAULTED ENEMY'S BLOW TAKES THE ROW'S MORE, and every other enemy the landing's own blow (DTH-SPR-M-4,
		// 2026-12-14). It is struck whether or not the landing circle reaches it.
		Targets.AddUnique(Vaulted);
		TArray<AActor*> Others = Targets;
		Others.Remove(Vaulted);
		const bool bBegan = BeginAttackOn(Targets);
		HitScaledSharingWithAllies(Others, Consumed, Allies);
		HitTargets({Vaulted}, PercentHitScaledGivesAnAlly(Consumed) * (1.0f + VaultedOverMorePercent / 100.0f));
		if (bBegan)
		{
			EndAttack();
		}
	}
	else
	{
		// TO THE POINT IT LEFT, for a blink stating `PullsToStart=1` (the Void Spear's Vanishing Point, 2026-12-21): the
		// blow's own Pull, aimed there for as long as the blow lands. THE ENEMY NEAREST THAT POINT FIRST, so none is stopped
		// by the body of one that has yet to go the same way.
		//
		// OR TO WHERE IT ARRIVED, WHEN A ROW SAYS SO (`PullsToItsArrivalStat`, 2026-12-23). NAMED ONLY FOR A COPY CAST FROM ITS
		// OWN PLACE: with no point named the pull goes to the user, who stands there now, and ends against their body.
		const bool bToItsArrival = Params.bPullsToStart && WornRowStat(PullsToItsArrivalStat) > 0.0f;
		const FVector PullsTo = bToItsArrival ? ArrivedAt : Start;
		const bool bNamesThePoint = Params.bPullsToStart && (!bToItsArrival || bFreeRepeatHasOrigin);
		TGuardValue<TOptional<FVector>> Toward(PullsThisUseToward,
											   bNamesThePoint ? TOptional<FVector>(PullsTo) : TOptional<FVector>());
		if (Params.bPullsToStart)
		{
			Targets.Sort([&PullsTo](const AActor& A, const AActor& B)
			{
				return FVector::DistSquared2D(A.GetActorLocation(), PullsTo)
					< FVector::DistSquared2D(B.GetActorLocation(), PullsTo);
			});
		}
		// THE AREA IT STRIKES: round both ends for a blink that searched both, and round one for the rest. NONE for a trade
		// with one enemy, which strikes that enemy.
		TOptional<FCataclysmStruckArea> Arriving = AreaFor(LeapsBackward() ? Start : End, ScaledRadiusCm(), Params.MaxTargets);
		const bool bBothEnds = (Params.MovementMode == ECataclysmMovementMode::Blink
								|| Params.MovementMode == ECataclysmMovementMode::Swap)
			&& !bForwardThroughEnemies;
		if (bBothEnds)
		{
			Arriving = FCataclysmStruckArea(Start, End, ScaledRadiusCm());
		}
		if (SwappedTarget || (Params.bSwapsWithEnemy && TradePartner))
		{
			Arriving.Reset();
		}
		FCataclysmAreaStrike StrikingRound(*this, Arriving, -1.0f, Params.MaxTargets);
		TArray<FVector> StoodAt;
		for (const AActor* Target : Targets)
		{
			StoodAt.Add(IsValid(Target) ? Target->GetActorLocation() : FVector::ZeroVector);
		}
		HitScaledSharingWithAllies(Targets, Consumed, Allies);
		// AND IT IS READY AGAIN FOR ENOUGH ENEMIES DRAGGED, WHEN A ROW SAYS SO (Fall Inward, 2026-12-23).
		int32 Dragged = 0;
		for (int32 Index = 0; Index < Targets.Num(); ++Index)
		{
			const AActor* Target = Targets[Index];
			Dragged += IsValid(Target) && (UCataclysmSkillEffects::IsDead(Target)
										   || FVector::Dist2D(Target->GetActorLocation(), StoodAt[Index]) > 1.0)
				? 1
				: 0;
		}
		ReadyAgainFor(Dragged);
	}
	// AND WHOM THE ARRIVAL'S BLOW LANDED ON SHOWS IT, as with every other strike (2026-12-23).
	DrawOnWhomItLanded(Targets, LeapsBackward() ? Start : End);
	IgniteAroundConsumed(Consumed);

	// AND THE EFFECTS THE ROW NAMES, ON EVERY ENEMY THE ARRIVAL'S BLOW LANDED ON. Issue #2885, N22: the Sword's Pale
	// Stride, "Crippling it so it moves and attacks 30% slower for 3 seconds", the Spear's Pale Vault and the Crossbow's
	// Parting Shot. Until 2026-11-24 a Movement row's `Effect` was dropped here.
	LayTheRowsEffectsOn(Targets);

	// AND THE BOLTS, from where the use landed (`LoosesBolts`).
	if (!BoltTargets.IsEmpty())
	{
		LooseBoltsAt(BoltTargets);
	}

	// AND THE CASTER'S OWN MINIONS WHERE IT STRUCK EXPLODE, WHEN THE ROW SAYS SO. Issue #2885, the Death draft's N3:
	// Barrow Leap, Open Grave and Grave Return. After the blow and its curse, as "land in a burst of grave-cold,
	// Crippling every enemy within 4 meters ... Every minion of yours within it explodes as you land" orders them.
	DetonateWhereItArrived(Start, End);

	// AND THE CASTER'S SKILL TRAPS NEAR THE SLAMMED ENEMY GO OFF, WHEN THE ROW SAYS SO. W11, the War weapon skills
	// (issue #2972): the Spear's Cavalry Charge, "On arrival, slam them into the ground -- any active trap within 3
	// meters of the landing point is immediately triggered centered on the slammed enemy." After the blow, whose drag
	// has carried the impaled enemy to where the caster stopped, so the set-off is centred where it now lies.
	SetOffTrapsOnArrival(Self, Targets, ArrivedAt);

	// AND THE COOLDOWN COMES BACK IF THE ARRIVAL KILLED. The Axe's Emberhaul:
	// "if the arrival kills them, the axe comes back ready to throw again."
	//
	// ASKED OF THE TARGETS THIS MOVE HIT, and not of any kill anywhere. The row
	// says the ARRIVAL has to kill, so a creature that happened to die of a burn
	// somewhere else does not return the axe.
	//
	// AFTER THE BLOW, because a target is not dead until it has been struck. The
	// death is recorded by whatever the damage killed, which runs inside
	// `HitScaled` above.
	if (!Params.RefundsCooldown.IsEmpty())
	{
		for (AActor* Target : Targets)
		{
			// EITHER THE DEATH HAS BEEN RECORDED OR THE HEALTH HAS RUN OUT.
			// Asking only whether it is marked dead ties this to the order in
			// which the damage and the death path run, and a creature at no
			// health has been killed by the arrival whichever of the two got
			// there first.
			if (UCataclysmSkillEffects::IsDead(Target) || AtNoHealth(Target))
			{
				RefundCooldown();
				break;
			}
		}
	}

	// AND THE ONE WHOSE DEATH GAVE THE SKILL BACK SHOWS IT, the first of them, by the row's own words or by a worn row's (Flashpoint: "killing
	// an enemy with Flashpoint's burst resets Flashpoint's cooldown").
	if (bItWaited && CheckCooldown(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), nullptr))
	{
		AActor* const* const Killed = Targets.FindByPredicate([this](const AActor* One)
		{
			return IsValid(One) && (UCataclysmSkillEffects::IsDead(One) || AtNoHealth(One));
		});
		if (Killed)
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Eaten, (*Killed)->GetActorLocation(), Self->GetActorLocation(), *Killed);
			// AND THE WEAPON IT FLIES INTO GLOWS as it comes there, the one THIS skill strikes with. Only when something flies: Emberhaul, which
			// a kill gives back too, has no look for that.
			if (const ACharacter* const Holder = Cast<ACharacter>(Self);
				Holder && !CastingDevice() && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Eaten))
			{
				const FName Type = TypeItsEffectsAreDrawnAs();
				FCataclysmSkillBodies::HeatWeapon(*Holder, FCataclysmSkillVisuals::ForType(FCataclysmSkillVisuals::AnyStrike, Type), Type, 0.25f,
												  /*HeldFor=*/LooksAs());
			}
		}
	}

	// Cinder Rush's charge "leaves a trail of fire behind you", so the ground
	// burns along the whole run. Infernal Plunge's leap leaves "a pool of lava"
	// where it landed and Emberstep's blink burns "both points", so for those two
	// the far end is a point and the ground there is a patch. The blink's other
	// patch was already left at the start, above.
	if (Params.MovementMode == ECataclysmMovementMode::Charge)
	{
		LeaveGroundAlong(Start, ArrivedAt);
	}
	else
	{
		// ONE CAST'S WITH THE PATCH AT THE START, when that one follows the creature. See `BothEnds`.
		TGuardValue<TSharedPtr<FCataclysmOneCastsSweeps>> Laying(LayingForOneCast, BothEnds);
		LeaveGroundAt(ArrivedAt);
	}

	// AND A ROW'S ZONES WHERE IT ARRIVED: the end of "both start and end", and "charge skills leave a persistent
	// AOE zone at the impact point". EACH ROW DOES WHAT ITS SENTENCE SAYS, so a charge skill under both leaves two
	// zones here. Ruled 2026-10-06.
	LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, ArrivedAt);
	LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, ArrivedAt);

	// AND THREE MORE THINGS A ROW MAKES A MOVEMENT SKILL DO, each nothing for a character with no such row. Ruled
	// 2026-10-07. AFTER THE SKILL'S OWN BLOW AND WHAT FOLLOWS FROM IT, so a kill one of these makes is not counted
	// as the arrival's. THE PULL IS LAST, so who the two hits reach does not depend on whether the pull is worn.
	HitAlongThePath(Start, ArrivedAt);
	// AND HOLLOW STEP'S "hits each one": every enemy on the line its own hit did not strike, once.
	if (bHollowStep)
	{
		HitTheLineOnce(Start, ArrivedAt, Targets);
	}
	// AND A PLOUGH'S "striking every enemy in your path": every enemy within `PloughPathHalfWidthCm` of the line it
	// covered, widened by area of effect, at the skill's own percent (ruled 2026-12-13: 100% of the skill's hit). NOT
	// ONE ITS SHOCKWAVE STRUCK (`Targets`), ruled the same day: an enemy both on the path and in the shockwave is struck
	// by the shockwave alone. NOT ALSO HOLLOW STEP'S LINE, so no enemy on the path is struck twice by the two.
	else if (bPloughs)
	{
		HitTheLineOnce(Start, ArrivedAt, Targets, PloughPathHalfWidthCm * AreaOfEffectMultiplier());
	}
	// AND PALE VAULT'S FISSURE, from where it landed on, the way it went (DTH-SPR-M-5, 2026-12-19). After the landing's
	// own blow, as the plough's path is. Nothing with no row.
	StrikeTheFissure(Start, ArrivedAt, Targets);
	ExplodeAtBothEnds(Start, ArrivedAt);
	PullNearbyToWhereItArrived();

	// AND THE TERRAIN, WHERE IT LANDED. The Warhammer's Crater is the only
	// Movement row that leaves any: "Rise and fall on a point up to 9 meters
	// away, breaking the ground open into a pit 10 meters across."
	//
	// AT THE ARRIVAL AND NOT ALONG THE RUN, for every mode. A pit is a hole
	// where the hammer came down, and no movement row leaves a wall -- which is
	// the only kind whose two ends differ. Passing the arrival twice makes it the
	// circle it is.
	LeaveTerrainAlong(ArrivedAt, ArrivedAt);

	// AND A TEAR BETWEEN THE TWO PLACES, WHEN A ROW SAYS SO (Step Between, 2026-12-23).
	LeaveATear(Start, ArrivedAt);
	// AND EVERYBODY NEAR THE PLACE A TRADE LEFT ATTACKS THE ENEMY PUT THERE, WHEN A ROW SAYS SO (Trade Places, 2026-12-23).
	SetTheOthersOn(Params.bSwapsWithEnemy ? TradePartner : nullptr, Start);

	// AND A LEAP A ROW LETS RETURN STAYS RUNNING FOR ITS SECONDS, everything above done (Open Grave's skill
	// enchantment, DTH-GAX-M-5, 2026-12-14). See `MovementReturnsWithinSecondsStat`.
	if (OpenTheReturnWindow(Start))
	{
		return;
	}

	// AND A CHARGE A ROW CHAINS RUSHES AGAIN WHILE ITS KEY IS HELD (Severing Rush's skill enchantment, DTH-FST-M-1,
	// 2026-12-14). See `MovementRushesWhileHeldStat`.
	if (ChainAnotherRush())
	{
		return;
	}

	// AND A LEAP TWO ROWS CHAIN LEAPS ON TO THE NEXT ENEMY, everything above done (Savage Leap's skill enchantment,
	// WAR-GAX-M-1, 2026-12-19), or a charge that arrives once carries on to it (Flashpoint's, DEM-SW-M-1, 2026-12-21). With
	// no enemy in reach it ends here as it does without the rows. See `MovementLeapChainReachMetresStat`.
	if (BeginTheLeapChain(Targets))
	{
		return;
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

bool UCataclysmMovementSkill::ChainAnotherRush()
{
	++RushesMade;
	UWorld* World = GetWorld();
	if (!World || !bRushKeyHeld || RushesMade >= RushesWhileHeld())
	{
		return false;
	}
	World->GetTimerManager().SetTimer(RushTimer, this, &UCataclysmMovementSkill::RushAgain,
									  bLandingFromTheFlight ? SecondsAfterARushThatRan : SecondsBetweenRushes, /*bLoop=*/false);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' rushed %d of %d; the next follows while the key is held."), *SkillName,
		   RushesMade, RushesWhileHeld());
	return true;
}

void UCataclysmMovementSkill::RushAgain()
{
	if (!IsActive() || !bRushKeyHeld)
	{
		return;
	}
	bRushingAgain = true;
	ActivateAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), nullptr);
	bRushingAgain = false;
}

bool UCataclysmMovementSkill::IsGoneOrDead(const AActor* Who)
{
	return !IsValid(Who) || UCataclysmSkillEffects::IsDead(Who) || AtNoHealth(Who);
}

bool UCataclysmMovementSkill::OpenTheReturnWindow(const FVector& From)
{
	UWorld* World = GetWorld();
	const float Seconds = ReturnsWithinSeconds();
	if (!World || Seconds <= 0.0f || bMayReturn)
	{
		return false;
	}
	// NONE FOR A PARTNER THE TRADE ITSELF KILLED: there is nobody to trade back with, and the key would wait for nothing.
	const bool bTrades = Params.MovementMode == ECataclysmMovementMode::Swap;
	if (bTrades && IsGoneOrDead(SwappedWith.Get()))
	{
		return false;
	}
	bMayReturn = true;
	ReturnTo = From;
	// SEEN FOR AS LONG AS A PRESS GOES BACK THERE, as a mark that a skill leaves is.
	if (AActor* const Self = Avatar())
	{
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = From;
		Place.Body = Self;
		FCataclysmSkillVisuals::EndLasting(MarkOfTheReturn);
		MarkOfTheReturn = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Mark, Place);
	}
	bKeyReleasedSinceTheLeap = bKeyCameUpInTheAir;
	bKeyCameUpInTheAir = false;

	// THE MOVE'S END IS NOTED AT THE LANDING, AS IT IS FOR EVERY LEAP, and not when the window closes: Arrival's clock
	// and Glancing Cuts' record count from the end of a paid movement use (`EndAbility`), and the window must not move
	// them by up to its seconds. Cleared, so `EndAbility` does not note it a second time.
	if (bPaidForThisUse && GetDesignedSlot() == ECataclysmAbilitySlot::Movement)
	{
		if (UCataclysmAbilitySystemComponent* Mover =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			Mover->NoteMovementSkillEnded();
		}
	}
	bPaidForThisUse = false;

	World->GetTimerManager().SetTimer(ReturnWindowTimer, this, &UCataclysmMovementSkill::ReturnWindowIsOver, Seconds,
									  /*bLoop=*/false);
	TradedWith = bTrades ? SwappedWith.Get() : nullptr;
	UE_LOG(LogCataclysm, Log, TEXT("'%s' may go back within %.1f seconds."), *SkillName, Seconds);
	return true;
}

void UCataclysmMovementSkill::ReturnWindowIsOver()
{
	if (!bMayReturn || !IsActive())
	{
		return;
	}
	bMayReturn = false;
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UCataclysmMovementSkill::InputPressed(const FGameplayAbilitySpecHandle Handle,
										   const FGameplayAbilityActorInfo* ActorInfo,
										   const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);
	// A KEY HELD DOWN IS PRESSED AGAIN EVERY FRAME, so only one that came up in the air counts. See `LandTheLeap`.
	// THE LATEST PRESS IS THE ONE KEPT (the owner, 2026-12-12), so this one takes the place of a press saved before it.
	if (bInTheAir && bKeyCameUpInTheAir)
	{
		bPressedAgainInTheAir = true;
		bKeyCameUpInTheAir = false;
		if (UCataclysmAbilitySystemComponent* const Mine =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			Mine->ForgetTheSavedPress();
		}
	}

	// A LEAP'S RETURN (DTH-GAX-M-5, 2026-12-14), and only a press made after the key came up. See
	// `MovementReturnsWithinSecondsStat`.
	if (bMayReturn && bKeyReleasedSinceTheLeap)
	{
		if (Params.MovementMode == ECataclysmMovementMode::Swap)
		{
			TradeBack();
			return;
		}
		LeapBack();
	}
}

const TCHAR* UCataclysmMovementSkill::SwapSetsOnPartnerSecondsStat = TEXT("swap_sets_on_partner_seconds");
const TCHAR* UCataclysmMovementSkill::SwapSetsOnPartnerWithinMetresStat = TEXT("swap_sets_on_partner_within_metres");

void UCataclysmMovementSkill::SetTheOthersOn(AActor* Partner, const FVector& Left) const
{
	const float Seconds = WornRowStat(SwapSetsOnPartnerSecondsStat);
	const float WithinCm = AreaFromWornRowsCm(SwapSetsOnPartnerWithinMetresStat);
	if (Seconds <= 0.0f || WithinCm <= 0.0f || !IsValid(Partner))
	{
		return;
	}
	for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Avatar(), Left, WithinCm))
	{
		UCataclysmMadness::SetUpon(Each, Partner, Seconds);
	}
}

void UCataclysmMovementSkill::TradeBack()
{
	AActor* Self = Avatar();
	AActor* Partner = TradedWith.Get();
	FVector SelfTo = FVector::ZeroVector;
	FVector PartnerTo = FVector::ZeroVector;
	if (!bMayReturn || !Self || !IsActive())
	{
		return;
	}
	const bool bNobodyToTradeWith = IsGoneOrDead(Partner);
	if (bNobodyToTradeWith || !EnemiesNearestTheAim(Self, /*bToBeMoved=*/true).Contains(Partner)
		|| !FitInEachOthersPlaces(Self, Partner, SelfTo, PartnerTo))
	{
		// THE KEY HAS TO COME UP AGAIN, or a held one would ask on every frame.
		bKeyReleasedSinceTheLeap = false;
		// THE PLAYER PRESSED A KEY THAT IS READY AGAIN: then this press is a new use. And with nobody left to trade back with
		// the use is over, ready or not.
		const FGameplayAbilitySpecHandle Handle = GetCurrentAbilitySpecHandle();
		const bool bIsReady = CanActivateAbility(Handle, GetCurrentActorInfo());
		if (bIsReady || bNobodyToTradeWith)
		{
			UCataclysmAbilitySystemComponent* const Mine =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
			EndAbility(Handle, GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
			if (bIsReady && Mine)
			{
				Mine->SaveTheLatestPress(Handle);
			}
		}
		return;
	}
	bMayReturn = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReturnWindowTimer);
	}

	// BOTH UNSWEPT, as the first trade puts them, and neither has walked.
	const FVector SelfWas = Self->GetActorLocation();
	const FVector PartnerWas = Partner->GetActorLocation();
	Partner->TeleportTo(PartnerTo, Partner->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
	UCataclysmMovement::NoteRelocatedInstantly(Partner, PartnerWas);
	if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Partner))
	{
		Creature->NoteDisplaced();
	}
	Self->TeleportTo(SelfTo, Self->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
	UCataclysmMovement::NoteRelocatedInstantly(Self, SelfWas);
	ArrivedAt = Self->GetActorLocation();
	DrawItsOwnEffects(ECataclysmVisualMoment::Leave, SelfWas, ArrivedAt, Self);
	DrawItsOwnEffects(ECataclysmVisualMoment::Way, SelfWas, ArrivedAt, Self);
	DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, ArrivedAt, ArrivedAt, Self);
	MakeItsOwnMovement(ECataclysmMovementPart::End);

	EnemiesHit = 1;
	HitScaledSharingWithAllies({Partner}, TArray<AActor*>(), TArray<AActor*>());
	LayTheRowsEffectsOn({Partner});
	SetTheOthersOn(Partner, SelfWas);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' traded %s back with %s."), *SkillName, *GetNameSafe(Self), *GetNameSafe(Partner));
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UCataclysmMovementSkill::LeapBack()
{
	AActor* Self = Avatar();
	if (!bMayReturn || !Self || !IsActive())
	{
		return;
	}
	bMayReturn = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReturnWindowTimer);
	}
	// THE CHARACTER ONLY: no knockdown, no explosion, no pit, no blow (Q2). Kept at its own height, as a leap is.
	const FVector Here = Self->GetActorLocation();
	Self->TeleportTo(FVector(ReturnTo.X, ReturnTo.Y, Here.Z), Self->GetActorRotation(), /*bIsATest=*/false,
					 /*bNoCheck=*/true);
	const FVector There = Self->GetActorLocation();
	DrawItsOwnEffects(ECataclysmVisualMoment::Leave, Here, There, Self);
	DrawItsOwnEffects(ECataclysmVisualMoment::Back, There, There + (There - Here).GetSafeNormal2D() * 100.0, Self);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' leapt %s back %.0f cm to where it began."), *SkillName, *GetNameSafe(Self),
		   FVector::Dist2D(Here, ReturnTo));
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

int32 UCataclysmMovementSkill::SetOffTrapsOnArrival(AActor* Self, const TArray<AActor*>& Struck,
													const FVector& ArrivedAtPoint)
{
	TrapsSetOff = 0;
	if (Params.SetsOffTrapsWithinCm <= 0.0f || !IsValid(Self))
	{
		return 0;
	}

	// ON THE SLAMMED ENEMY: the first the move struck that is still there, dead or alive -- a slam that killed it still
	// slammed it where it lies. The landing point when the move struck nothing.
	TrapSetOffCentre = ArrivedAtPoint;
	for (AActor* Slammed : Struck)
	{
		if (IsValid(Slammed))
		{
			TrapSetOffCentre = Slammed->GetActorLocation();
			break;
		}
	}

	// THE EXISTING FORCED SET-OFF, the plan's reading 11: the caster's own skill traps only, armed and unarmed alike
	// (its H4), each at most once in a chain (its H5 (b)). Recorded there; set off by the drain below.
	TrapsSetOff = ACataclysmMinion::SetOffSkillTrapsNear(Self, &TrapSetOffCentre, Params.SetsOffTrapsWithinCm,
														 /*bNearestOnly=*/false, /*Except=*/nullptr,
														 /*bEvenForADeadPlayer=*/false);
	if (TrapsSetOff > 0)
	{
		// NOW, OR WHEN THE ACTIVATION THAT LOCKED THE ABILITY LIST ENDS: the drain returns at once under that lock or
		// inside an event, and `ActOnWhatWaitedForTheAbilityList` sets the records off after the press (#2472).
		if (UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)))
		{
			Theirs->DrainQueuedSkillTrapSetOffs();
		}
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' set off %d of its caster's traps within %.1f m of %s."), *SkillName,
			   TrapsSetOff, Params.SetsOffTrapsWithinCm / 100.0f, *TrapSetOffCentre.ToCompactString());
	}
	return TrapsSetOff;
}

bool UCataclysmMovementSkill::HasMark() const
{
	const UWorld* World = GetWorld();
	return World && MarkExpiresAt > World->GetTimeSeconds();
}

void UCataclysmMovementSkill::FlickerOnce()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}

	// AND A ROW SENDING EACH ARRIVAL WHERE THE PLAYER POINTS TAKES THE ENEMY NEAREST THE AIM FIRST, read again at every
	// arrival (Everywhere at Once's skill enchantment, DEM-DAG-U-1, 2026-12-19). With none near the aim, the circuit below
	// chooses, as without the row, and its place is not moved. See `FlickerArrivesNearestAimStat`. THE SAME ARRIVAL AS
	// THE CIRCUIT'S, `ArriveAt` below, so the wall check and the place behind apply to it too: a creature nearest the aim
	// that the caster cannot see is passed over for this arrival and the circuit chooses (a judgement made when batch 4
	// merged the flicker fix, 2026-12-19).
	bLastArrivalChoseByAim = false;
	const auto ArriveAt = [this, Self](AActor* Next) -> bool
	{
		// AND ONE THE CASTER CAN SEE FROM WHERE IT STANDS, or it is passed over for this arrival (ruled by the
		// coordinating session, 2026-12-19). An arrival is put behind its creature, not swept, so without this a
		// flicker would carry the caster through a wall. The check is Shadow Step's (`CanSee`): nothing on
		// the visibility channel between the two middles, the two bodies left out. Walls and pillars block that
		// channel; a character does not (`UCataclysmCommand::ThingsCommandedInSightOf` gives the profiles), so an
		// enemy standing between is no cover. A creature passed over is tried again on a later arrival, from wherever
		// the caster then stands.
		if (!UCataclysmMovement::CanSee(Self, Next))
		{
			return false;
		}

		// BEHIND THE CREATURE, PUT THERE RATHER THAN SWEPT TOWARD IT (ruled a bug by the coordinating session,
		// 2026-12-19). Until then each arrival was `MoveWithoutSticking` aimed at the creature's feet, a sweep, so a
		// real enemy standing between stopped the caster short: it arrived behind the wrong enemy and struck the
		// chosen one from metres away. Demonic batch 4's window found it; the flicker's first test used fighters with
		// overlap-only collision, which a sweep passes through. `PlaceBehind` is Shadow Step's move: behind the
		// creature, opposite its facing, capsules touching, at the caster's height, unswept; where that has no room,
		// the nearest free spot (`FindTeleportSpot`) or beside it; out of any other enemy; facing it. "Striking each
		// from behind as you arrive." A creature behind a wall is not chosen, above.
		const FVector SelfWas = Self->GetActorLocation();
		// HOLLOW STEP: each arrival passes through enemies and never ends inside one, the creature arrived at included.
		const bool bThroughEnemies = PassesThroughEnemies();
		if (bThroughEnemies)
		{
			PassThroughEnemies(true);
		}
		UCataclysmMovement::PlaceBehind(Self, Next);
		ArrivedAt = Self->GetActorLocation();
		if (bThroughEnemies)
		{
			PassThroughEnemies(false);
			StepOutOfEnemies(SelfWas);
		}

		// EACH ARRIVAL OF A FLICKER IS AN INSTANT RELOCATION. Issue #2388.
		UCataclysmMovement::NoteRelocatedInstantly(Self, SelfWas);
		++Arrivals;

		// ONE CREATURE PER ARRIVAL. "Striking each from behind as you arrive" is
		// one blow at the one it arrived at, not a sweep of whatever is nearby.
		//
		// AND IT COUNTS AS A REAR HIT WITHOUT THIS FUNCTION SAYING SO. The row's
		// `RearHits=1` is read in `HitTargets`, which is also where the burn
		// rider fires, so both halves of "striking each from behind ... and
		// setting them alight" are handled by the blow rather than here.
		TArray<AActor*> One;
		One.Add(Next);
		HitScaled(One, TArray<AActor*>());
		// THE MOVEMENT FIRST, because the strokes go the way its blade goes. The fire goes on past the enemy, away from the user.
		MakeItsOwnMovement(ECataclysmMovementPart::Again,
						   FMath::Max(0.0f, GetWorld()->GetTimerManager().GetTimerRate(FlickerTimer)));
		const FVector Here = Self->GetActorLocation();
		const FVector There = Next->GetActorLocation();
		DrawItsOwnEffects(ECataclysmVisualMoment::Way, Here, There);
		DrawItsOwnEffects(ECataclysmVisualMoment::Hit, There, There + (There - Here), Next);
		// AND EVERY OTHER ENEMY ON THIS ARRIVAL'S LINE, once.
		if (bThroughEnemies)
		{
			HitTheLineOnce(SelfWas, ArrivedAt, One);
		}

		// AND THE ROW'S NAMED EFFECTS ON IT, as every arrival lays them. Issue #2885, N22.
		LayTheRowsEffectsOn(One);

		// AND ONE OF THE CASTER'S MINIONS BESIDE THE ENEMY IT STRUCK, WHEN A ROW SAYS SO (DTH-SW-U-4, 2026-12-19). In the
		// one arrival both an aimed arrival and the circuit's use, since Everywhere at Once's aim row (DEM-DAG-U-1) and this
		// one merged on 2026-12-19, so an arrival the aim chose brings a minion too.
		if (ArrivalBringsAMinion())
		{
			BringAMinionBeside(Next);
		}

		return true;
	};
	const FVector StoodAt = Self->GetActorLocation();
	if (AActor* Aimed = ArrivesNearestAimWithRows() ? EnemyNearestTheAimForAnArrival(AimPoint()) : nullptr)
	{
		if (ArriveAt(Aimed))
		{
			bLastArrivalChoseByAim = true;
			// A BURNING LINE TO WHERE THE PLAYER POINTS, which the arrivals that take their turns do not have.
			if (FVector::Dist2D(StoodAt, Self->GetActorLocation()) > SeenAsAStepCm)
			{
				DrawItsOwnEffects(ECataclysmVisualMoment::Step, StoodAt, Self->GetActorLocation(), Self);
			}
			NoteNobodyLeftToStrike(false);
			return;
		}
	}

	// THE NEXT ONE STILL STANDING, AND A SECOND LAP ROUND A FRESH CIRCLE WHEN THE FIRST FINDS NOBODY. Issue #2885, the
	// Death draft's N10, slice DS3: Danse Macabre, "re-gathering its circle". It gathers every living enemy within its
	// range of where the caster now stands, once a lap has found nobody, and goes on. A judgement of slice DS3: once a
	// circle is spent and not at each death, so the dance finishes a pack before it moves to the next. EVERY FLICKER DOES
	// IT SINCE 2026-12-21, the owner's answer: "Everywhere at Once goes on to new enemies within 10 meters when its first
	// ones are dead. Today only Danse Macabre does that."
	//
	// WITH NOBODY THERE EITHER IT STANDS WHERE IT IS AND STAYS UNTOUCHABLE rather than ending: the untargetability is
	// half of what the row paid for. Its user's other skills may be used again (`NoteNobodyLeftToStrike`).
	for (int32 Lap = 0; Lap < 2; ++Lap)
	{
		const int32 Count = FlickerCircuit.Num();
		for (int32 Tried = 0; Tried < Count; ++Tried)
		{
			AActor* Next = FlickerCircuit[NextInCircuit].Get();
			NextInCircuit = (NextInCircuit + 1) % Count;

			if (!IsValid(Next) || UCataclysmSkillEffects::IsDead(Next))
			{
				continue;
			}

			if (ArriveAt(Next))
			{
				NoteNobodyLeftToStrike(false);
				return;
			}
		}

		// NOBODY TO STRIKE IN THIS CIRCLE. A second lap round a fresh one, and when that is empty too, or nobody in it can
		// be seen, it stands where it is.
		if (Lap > 0 || !GatherAFreshCircle(Self->GetActorLocation()))
		{
			NoteNobodyLeftToStrike(true);
			return;
		}
	}
}

void UCataclysmMovementSkill::NoteNobodyLeftToStrike(const bool bNobody)
{
	// AN ARRIVAL'S OWN BLOW MAY HAVE ENDED THE SKILL, whose end has let the others go already.
	if (bNobodyLeftToStrike == bNobody || !IsActive())
	{
		return;
	}
	bNobodyLeftToStrike = bNobody;

	// A PLAYER'S PRESS ALONE KEEPS THE OTHERS WAITING, as `CommitAndBegin` decides it: never a free start, and never
	// anybody else's use.
	UCataclysmAbilitySystemComponent* User =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!User || bFreeRepeat || !Cast<ACataclysmPlayerState>(User->GetOwnerActor()))
	{
		return;
	}
	if (bNobody)
	{
		User->NoteSkillUseEnded(GetCurrentAbilitySpecHandle());
	}
	else
	{
		User->NoteSkillUseBegan(GetCurrentAbilitySpecHandle(), 0.0f, /*bWholeRunBlocks=*/true);
	}
}

void UCataclysmMovementSkill::EndFlickersWithNobodyLeft(UCataclysmAbilitySystemComponent* User)
{
	if (!User)
	{
		return;
	}
	// COLLECTED FIRST: ending an ability may change the list being walked.
	TArray<UCataclysmMovementSkill*> Ending;
	for (const FGameplayAbilitySpec& Spec : User->GetActivatableAbilities())
	{
		UCataclysmMovementSkill* Flicker = Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance());
		if (Flicker && Flicker->IsActive() && Flicker->bNobodyLeftToStrike && !Flicker->bFreeRepeat)
		{
			Ending.Add(Flicker);
		}
	}
	for (UCataclysmMovementSkill* Flicker : Ending)
	{
		// AND ITS SAFETY ENDS WITH IT, or the skill just used would be used by somebody nothing can touch. Every timed
		// untargetable on a character is one effect (`ApplyTagForDuration`), so this takes off another's too, which no
		// other skill leaves running past its own end.
		if (Flicker->Params.bUntargetable)
		{
			User->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(UCataclysmSkillEffects::UntargetableTag()));
		}
		UE_LOG(LogCataclysm, Log, TEXT("'%s' had nobody left to strike and ends at the use of another skill."),
			   *Flicker->SkillName);
		Flicker->FinishFlicker();
	}
}

const TCHAR* UCataclysmMovementSkill::FlickerArrivesNearestAimStat = TEXT("flicker_arrives_nearest_aim");

bool UCataclysmMovementSkill::ArrivesNearestAimWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Everywhere at Once's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(FlickerArrivesNearestAimStat), SkillTags, 0.0f) > 0.0f;
}

AActor* UCataclysmMovementSkill::EnemyNearestTheAimForAnArrival(const FVector& Aim) const
{
	const AActor* Self = Avatar();
	const UWorld* World = GetWorld();
	const float ReachCm = ScaledRangeCm();
	if (!Self || !World || ReachCm <= 0.0f)
	{
		return nullptr;
	}

	// SHADOW STEP'S SHAPE (`UCataclysmShadowImages::ShadowStepTarget`): every living enemy within the flicker's own reach
	// of where the run began, the one whose body is nearest the aim, within `ArrivalNearestAimCm` of it. NO SIGHT TEST:
	// the circuit gathered at the cast makes none.
	AActor* Chosen = nullptr;
	float Nearest = TNumericLimits<float>::Max();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, FlickerBeganAt, ReachCm))
	{
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy)
			|| FVector::Dist2D(FlickerBeganAt, Enemy->GetActorLocation()) > ReachCm)
		{
			continue;
		}
		const float FromAim = FMath::Max(0.0f, static_cast<float>(FVector::Dist2D(Aim, Enemy->GetActorLocation()))
												   - UCataclysmTargeting::BodyRadiusOf(Enemy));
		if (FromAim > ArrivalNearestAimCm || FromAim >= Nearest)
		{
			continue;
		}
		Nearest = FromAim;
		Chosen = Enemy;
	}
	return Chosen;
}

bool UCataclysmMovementSkill::GatherAFreshCircle(const FVector& Around)
{
	// AN ARRIVAL A ROW AIMS IS KEPT WITHIN REACH OF THE CIRCLE IT GOES ROUND NOW (DEM-DAG-U-1).
	FlickerBeganAt = Around;
	FlickerCircuit.Reset();
	NextInCircuit = 0;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Avatar(), Around, ScaledRangeCm(), Params.MaxTargets))
	{
		if (!UCataclysmSkillEffects::IsDead(Enemy))
		{
			FlickerCircuit.Add(Enemy);
		}
	}
	if (FlickerCircuit.IsEmpty())
	{
		return false;
	}

	++FreshCirclesGathered;
	EnemiesHit += FlickerCircuit.Num();
	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' gathered a fresh circle of %d enemies, its last having fallen."), *SkillName, FlickerCircuit.Num());
	return true;
}

bool UCataclysmMovementSkill::NoteADeathWhileItRuns(const AActor* Victim)
{
	if (!IsActive() || Params.MovementMode != ECataclysmMovementMode::Flicker
		|| !UCataclysmKillFervour::CountsTheDeathsWhileItRuns(Params))
	{
		// Every move but a running flicker counting deaths: Danse Macabre's alone.
		return false;
	}

	++DeathsDuringTheFlicker;
	AActor* Self = Avatar();

	// "EVERY ENEMY THAT DIES DURING THE DANCE GIVES YOU 5 FERVOUR." Issue #2885, the Death draft's N6, slice DS3: paid
	// for every death heard of while it runs, whether or not the dance's ceiling has been reached.
	if (Params.KillFervour > 0.0f && Self)
	{
		// WHOEVER KILLED IT, and a kill's payment only when it is the dancer's kill (Cold Blood, DTH-SW-P-4).
		UCataclysmFervour::GainStated(UCataclysmTargeting::AbilitySystemOf(Self), Params.KillFervour,
									  /*bForAKill=*/UCataclysmKillFervour::IsCreditedTo(Victim, Self));
	}

	// "AND ADDS HALF A SECOND TO IT, UP TO 8 SECONDS IN ALL." Issue #2885, N10. The stop timer is reset to what is left
	// plus what is added, as Butcher's Heat lengthens its own, since a timer manager cannot add to a running timer. What
	// is added stops at the ceiling; a flicker already finishing is not brought back.
	UWorld* World = GetWorld();
	const float Ceiling = Params.MaxDuration > 0.0f ? Params.MaxDuration : TNumericLimits<float>::Max();
	const float Added = FMath::Min(Params.DurationPer, Ceiling - FlickerSecondsInAll);
	if (!World || Added <= 0.0f)
	{
		return true;
	}
	const float Remaining = World->GetTimerManager().GetTimerRemaining(StopTimer);
	if (Remaining <= 0.0f)
	{
		return true;
	}

	FlickerSecondsInAll += Added;
	World->GetTimerManager().SetTimer(
		StopTimer, this, &UCataclysmMovementSkill::FinishFlicker, Remaining + Added, /*bLoop=*/false);

	// AND NOTHING CAN TOUCH THE DANCER FOR THE LONGER DANCE. The tag is refreshed to the longer length, which a refresh
	// of a running application allows (`ApplyTagForDuration`).
	if (Params.bUntargetable && Self)
	{
		UCataclysmSkillEffects::ApplyUntargetable(Self, Self, Remaining + Added);
	}
	return true;
}

const UCataclysmMovementSkill* UCataclysmMovementSkill::RunningAdvanceOn(
	const AActor* Who)
{
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return nullptr;
	}

	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}

		const UCataclysmMovementSkill* Running =
			Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance());

		// A LASTING CHARGE AND NOTHING ELSE. Every other movement mode ends in
		// the frame it activates, so it could never be found here anyway; the
		// two tests are what say this asks about a charge rather than about
		// having a Movement skill at all.
		if (Running
			&& Running->Params.MovementMode == ECataclysmMovementMode::Charge
			&& Running->Params.Duration > 0.0f)
		{
			return Running;
		}
	}

	return nullptr;
}

bool UCataclysmMovementSkill::IsBeingWalkedByASkill(const AActor* Who)
{
	return RunningAdvanceOn(Who) != nullptr;
}

bool UCataclysmMovementSkill::IsCarriedByASkill(const AActor* Who)
{
	if (IsBeingWalkedByASkill(Who))
	{
		return true;
	}
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return false;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		const UCataclysmMovementSkill* Running =
			Spec.IsActive() ? Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Running && Running->bFlying)
		{
			return true;
		}
	}
	return false;
}

const TCHAR* UCataclysmMovementSkill::LeapHeldSinkSecondsStat = TEXT("leap_held_sink_seconds");

float UCataclysmMovementSkill::HeldSinkSeconds() const
{
	if (Params.MovementMode != ECataclysmMovementMode::Leap)
	{
		return 0.0f;
	}
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(LeapHeldSinkSecondsStat), SkillTags, 0.0f)) : 0.0f;
}

bool UCataclysmMovementSkill::IsSinking(const AActor* Who)
{
	return StayOf(Who) != nullptr;
}

UCataclysmMovementSkill* UCataclysmMovementSkill::StayOf(const AActor* Who)
{
	const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Who);
	if (!AbilitySystem)
	{
		return nullptr;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		UCataclysmMovementSkill* Running = Spec.IsActive()
			? Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance())
			: nullptr;
		if (Running && (Running->IsSunk() || Running->IsInside() || Running->bHanging || Running->bUnderTheFloor))
		{
			return Running;
		}
	}
	return nullptr;
}

void UCataclysmMovementSkill::BeginTheSink()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float Seconds = HeldSinkSeconds();
	if (!Self || !World || Seconds <= 0.0f)
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		return;
	}
	bSunk = true;
	HoldTheBlowBack();

	// NOTHING CAN TOUCH IT, for at most the row's seconds: untargetable stops every blow (`ApplyHit`) and leaves what
	// already burns burning (Q16). Taken back at the burst, since the sentence's "up to" ends when the key is let go.
	// The timer below bounds it to the row's seconds. HIDDEN WHILE SUNK (Q17): the placeholder for a body lowered into
	// the ground, which the art can replace.
	HideUntouchable();

	World->GetTimerManager().SetTimer(SinkTimer, this, &UCataclysmMovementSkill::BurstFromTheSink, Seconds,
									  /*bLoop=*/false);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' sank %s into the ground for up to %.1f seconds."), *SkillName,
		   *GetNameSafe(Self), Seconds);
}

void UCataclysmMovementSkill::HideUntouchable()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}
	// ONE LOOSE TAG OF ITS OWN, ruled by the coordinating session 2026-12-13: only what this added is taken back, so an
	// untargetable from another source outlasts it. A timed effect cannot do that, because every timed untargetable on
	// a character is merged into one effect.
	if (UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(Self))
	{
		Mine->AddLooseGameplayTag(UCataclysmSkillEffects::UntargetableTag());
		bSinkMadeUntargetable = true;
	}
	Self->SetActorHiddenInGame(true);
}

TArray<AActor*> UCataclysmMovementSkill::EnemiesNearestTheAim(AActor* Self, bool bToBeMoved) const
{
	if (!Self)
	{
		return TArray<AActor*>();
	}
	TArray<AActor*> Found =
		UCataclysmTargeting::FindEnemiesInSphere(Self->GetWorld(), Self, Self->GetActorLocation(), ScaledRangeCm());
	Found.RemoveAll([Self, bToBeMoved](const AActor* Enemy)
	{
		const ACataclysmCharacterBase* Body = Cast<ACataclysmCharacterBase>(Enemy);
		return UCataclysmSkillEffects::IsUntargetable(Enemy) || Enemy->IsA<ACataclysmFloorSourceCharacter>()
			|| (bToBeMoved && (!CanBeRelocatedByARow(Enemy) || (Body && Body->NothingMovesIt())))
			|| !UCataclysmMovement::CanSee(Self, Enemy);
	});
	// THE BODY NEAREST THE AIM, as Shadow Step measures it, but however far from it: these skills go to an enemy or are
	// refused, so a press beside one goes to it.
	const FVector Aim = AimPoint();
	const auto FromAim = [&Aim](const AActor& Enemy)
	{
		return FVector::Dist2D(Aim, Enemy.GetActorLocation()) - UCataclysmTargeting::BodyRadiusOf(&Enemy);
	};
	Found.StableSort([&FromAim](const AActor& A, const AActor& B) { return FromAim(A) < FromAim(B); });
	return Found;
}

bool UCataclysmMovementSkill::HasNoEnemyToGoTo(AActor* Self, const FCataclysmSkillShapeParams& Now) const
{
	const bool bTrades = Now.MovementMode == ECataclysmMovementMode::Swap && Now.bSwapsWithEnemy;
	return (bTrades || Now.MovementMode == ECataclysmMovementMode::Inside)
		&& EnemiesNearestTheAim(Self, /*bToBeMoved=*/bTrades).IsEmpty();
}

void UCataclysmMovementSkill::StepInside(AActor* Host)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || !IsValid(Host))
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
		return;
	}
	bInside = true;
	HoldTheBlowBack();
	HostOfTheStay = Host;
	HostStoodAt = Host->GetActorLocation();
	WentInFrom = Self->GetActorLocation();
	WentInAtSeconds = World->GetTimeSeconds();
	HostPercentDealt = 0.0f;
	HideUntouchable();

	// OTHER BODIES PASS THROUGH ITS OWN, so the enemy it is inside still walks. IT IS STILL FOUND, because a search
	// asks what a body is and not what it blocks: that is why the others still come for it.
	LetOtherBodiesPass(true);
	// A STEP ON FROM A DEAD ONE STAYS FOR A MOMENT ONLY, and a row may let the first stay be longer (2026-12-23).
	const float StaysFor =
		StepsOnMade > 0 ? StepOnStaysSeconds : FMath::Max(Params.Duration, WornRowStat(InsideStaySecondsStat));
	UE_LOG(LogCataclysm, Log, TEXT("'%s' took %s inside %s for up to %.2f seconds."), *SkillName, *GetNameSafe(Self),
		   *GetNameSafe(Host), StaysFor);
	FollowTheHost();

	if (bFreeRepeat)
	{
		ComeOut();
		return;
	}
	World->GetTimerManager().SetTimer(StayTimer, this, &UCataclysmMovementSkill::ComeOut, StaysFor, /*bLoop=*/false);
	World->GetTimerManager().SetTimer(FollowTimer, this, &UCataclysmMovementSkill::FollowTheHost, FollowEverySeconds,
									  /*bLoop=*/true);
}

void UCataclysmMovementSkill::FollowTheHost()
{
	AActor* Self = Avatar();
	AActor* Host = HostOfTheStay.Get();
	if (!bInside || !Self)
	{
		return;
	}
	// ONE THAT DIED IS CUT OUT OF AS ANY OTHER. ONE THAT IS GONE WITHOUT HAVING DIED is not (`ComeOut` ends the stay).
	if (!IsValid(Host) || UCataclysmSkillEffects::IsDead(Host))
	{
		ComeOut();
		return;
	}
	HostStoodAt = Host->GetActorLocation();
	SteerTheHost(Host);

	// ITS FEET WHERE THE ENEMY'S ARE, as a trade puts them (`FitInEachOthersPlaces`). NOT GROUND THE CHARACTER WALKED.
	const UPrimitiveComponent* SelfBody = Cast<UPrimitiveComponent>(Self->GetRootComponent());
	const UPrimitiveComponent* HostBody = Cast<UPrimitiveComponent>(Host->GetRootComponent());
	const double SelfHalf = SelfBody ? SelfBody->GetCollisionShape().GetExtent().Z : 0.0;
	const double HostHalf = HostBody ? HostBody->GetCollisionShape().GetExtent().Z : 0.0;
	const FVector Was = Self->GetActorLocation();
	const FVector To(HostStoodAt.X, HostStoodAt.Y, HostStoodAt.Z - HostHalf + SelfHalf);
	if (const ACharacter* Character = Cast<ACharacter>(Self); Character && Character->GetCharacterMovement())
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
	}
	if (!Was.Equals(To, 0.1))
	{
		Self->SetActorLocation(To, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		UCataclysmMovement::NoteRelocatedInstantly(Self, Was);
	}
}

void UCataclysmMovementSkill::LeaveTheHost()
{
	if (!bInside)
	{
		return;
	}
	bInside = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StayTimer);
		World->GetTimerManager().ClearTimer(FollowTimer);
	}
	AActor* Self = Avatar();
	LetOtherBodiesPass(false);
	if (Self && !bEndsWhereItStands)
	{
		// "OUT THROUGH ITS BACK". WITH NO ROOM BEHIND IT OR BESIDE IT, back toward where the character went in, until
		// it stands in nobody.
		const FVector Was = Self->GetActorLocation();
		if (const AActor* Host = HostOfTheStay.Get(); IsValid(Host))
		{
			UCataclysmMovement::PlaceBehind(Self, Host);
		}
		UCataclysmMovement::StepOutOfEnemies(Self, WentInFrom);
		UCataclysmMovement::NoteRelocatedInstantly(Self, Was);
		ArrivedAt = Self->GetActorLocation();
	}
	RiseFromTheSink();
}

void UCataclysmMovementSkill::ComeOut()
{
	const UWorld* World = GetWorld();
	if (!bInside || !IsActive() || !World)
	{
		return;
	}
	AActor* Host = HostOfTheStay.Get();
	// ONE THAT DIED AND IS GONE ALREADY IS COME OUT OF AS ANY DEAD ONE: a creature without a death clip is taken out of the world in
	// the frame after its death, before the stay's next look at it. One taken away alive, with its floor, is not.
	const AActor* const Gone = HostOfTheStay.Get(/*bEvenIfPendingKill=*/true);
	if (!IsValid(Host) && !(Gone && (UCataclysmSkillEffects::IsDead(Gone) || AtNoHealth(Gone))))
	{
		EndWhereItStands();
		return;
	}
	const float Held = bFreeRepeat ? 0.0f : static_cast<float>(World->GetTimeSeconds() - WentInAtSeconds);
	const float ShareHeld = FMath::Clamp(Held / FMath::Max(Params.Duration, UE_KINDA_SMALL_NUMBER), 0.0f, 1.0f);
	const float Percent = FMath::Lerp(Params.MinDamagePercent, Params.MaxDamagePercent, ShareHeld);
	LeaveTheHost();

	// OUT OF ONE IT STEPPED ON INTO: that enemy alone, at the row's percent, from behind; then on again if it dies.
	if (StepsOnMade > 0)
	{
		EnemiesHit = 0;
		if (IsValid(Host) && !UCataclysmSkillEffects::IsDead(Host))
		{
			TGuardValue<bool> FromBehind(Params.bRearHits, true);
			HostPercentDealt = WornRowStat(InsideStepsOnPercentStat);
			EnemiesHit = 1;
			HitTargets({Host}, HostPercentDealt);
			LayTheRowsEffectsOn({Host});
		}
		if (!StepOnFromTheDead())
		{
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		}
		return;
	}

	// ROUND THE ENEMY IT WAS INSIDE, where the others have crowded, and not round where the character now stands. ONE
	// ATTACK, whose blow on that enemy has its own figure, as a vault's has.
	HostStoodAt = GatherBeforeTheStrike(HostStoodAt);
	TArray<AActor*> Others = UCataclysmTargeting::FindEnemiesInSphere(World, Avatar(), HostStoodAt, ScaledRadiusCm());
	Others.Remove(Host);
	const bool bHostLives = IsValid(Host) && !UCataclysmSkillEffects::IsDead(Host);
	TArray<AActor*> Everyone = Others;
	if (bHostLives)
	{
		Everyone.Insert(Host, 0);
	}
	EnemiesHit = Everyone.Num();
	const bool bBegan = BeginAttackOn(Everyone);
	{
		FCataclysmAreaStrike RoundTheHost(*this, AreaFor(HostStoodAt, ScaledRadiusCm()));
		if (bHostLives)
		{
			// ALWAYS FROM BEHIND, whichever way it turned and wherever there was room to come out. THIS BLOW ALONE.
			TGuardValue<bool> FromBehind(Params.bRearHits, true);
			HostPercentDealt = Percent;
			HitTargets({Host}, Percent);
		}
		HitScaled(Others, TArray<AActor*>());
		if (bBegan)
		{
			EndAttack();
		}
	}
	LayTheRowsEffectsOn(Everyone);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' brought %s out of %s after %.2f seconds: %.0f%% to it, and %d others struck."),
		   *SkillName, *GetNameSafe(Avatar()), *GetNameSafe(Host), Held, HostPercentDealt, Others.Num());
	// AND ON INTO THE NEXT, WHEN THIS ONE IS DEAD AND A ROW SAYS SO (2026-12-23).
	if (IsActive() && StepOnFromTheDead())
	{
		return;
	}
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UCataclysmMovementSkill::EndWhereItStands()
{
	TGuardValue<bool> WhereItStands(bEndsWhereItStands, true);
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, /*bWasCancelled=*/true);
}

int32 UCataclysmMovementSkill::EndEveryStay(UWorld& World)
{
	TArray<UCataclysmMovementSkill*> Staying;
	for (TActorIterator<APawn> Who(&World); Who; ++Who)
	{
		if (UCataclysmMovementSkill* const Stay = StayOf(*Who))
		{
			Staying.Add(Stay);
		}
	}
	for (UCataclysmMovementSkill* Each : Staying)
	{
		UE_LOG(LogCataclysm, Log, TEXT("'%s' ends where its user stands: the floor is gone."), *Each->SkillName);
		Each->EndWhereItStands();
	}
	return Staying.Num();
}

const TCHAR* UCataclysmMovementSkill::InsideStepsOnWithinMetresStat = TEXT("inside_steps_on_within_metres");
const TCHAR* UCataclysmMovementSkill::InsideStepsOnPercentStat = TEXT("inside_steps_on_percent");
const TCHAR* UCataclysmMovementSkill::InsideStepsOnTimesStat = TEXT("inside_steps_on_times");

bool UCataclysmMovementSkill::StepOnFromTheDead()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const AActor* const Dead = HostOfTheStay.Get(/*bEvenIfPendingKill=*/true);
	const float WithinCm = WornRowStat(InsideStepsOnWithinMetresStat) * 100.0f;
	const bool bIsDead = !IsValid(Dead) || UCataclysmSkillEffects::IsDead(Dead) || AtNoHealth(Dead);
	if (!Self || !World || !bIsDead || WithinCm <= 0.0f || WornRowStat(InsideStepsOnPercentStat) <= 0.0f
		|| StepsOnMade >= FMath::RoundToInt(WornRowStat(InsideStepsOnTimesStat)) || UCataclysmSkillEffects::IsDead(Self))
	{
		return false;
	}
	FCollisionQueryParams Sight(SCENE_QUERY_STAT(CataclysmStepsOnInto), /*bInTraceComplex=*/false, Self);
	for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(World, Self, HostStoodAt, WithinCm))
	{
		FHitResult Wall;
		if (Each == Dead || UCataclysmSkillEffects::IsDead(Each) || AtNoHealth(Each) || UCataclysmSkillEffects::IsUntargetable(Each)
			|| Each->IsA<ACataclysmFloorSourceCharacter>()
			|| World->LineTraceSingleByChannel(Wall, HostStoodAt, Each->GetActorLocation(), ECC_Visibility, Sight))
		{
			continue;
		}
		++StepsOnMade;
		StepInside(Each);
		return true;
	}
	return false;
}

const TCHAR* UCataclysmMovementSkill::InsideStaySecondsStat = TEXT("inside_stay_seconds");
const TCHAR* UCataclysmMovementSkill::InsideHostObeysStat = TEXT("inside_host_obeys");

void UCataclysmMovementSkill::SteerTheHost(AActor* Host) const
{
	if (bFreeRepeat || StepsOnMade > 0 || WornRowStat(InsideHostObeysStat) <= 0.0f)
	{
		return;
	}
	const FVector Aim = AimPoint();
	for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Avatar(), Aim, HostAttacksWithinCm))
	{
		if (Each != Host && UCataclysmMadness::SetUpon(Host, Each, HostObeysForSeconds))
		{
			return;
		}
	}
	UCataclysmMadness::SendTo(Host, Aim, HostObeysForSeconds);
}

void UCataclysmMovementSkill::LetOtherBodiesPass(bool bPass)
{
	UPrimitiveComponent* Body = Avatar() ? Cast<UPrimitiveComponent>(Avatar()->GetRootComponent()) : nullptr;
	if (Body && bPass && !bOtherBodiesPass)
	{
		BodyMetPawnsWith = Body->GetCollisionResponseToChannel(ECC_Pawn);
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	}
	else if (Body && !bPass && bOtherBodiesPass)
	{
		Body->SetCollisionResponseToChannel(ECC_Pawn, BodyMetPawnsWith);
	}
	bOtherBodiesPass = bPass;
}

const TCHAR* UCataclysmMovementSkill::LeapHeldHangSecondsStat = TEXT("leap_held_hang_seconds");
const TCHAR* UCataclysmMovementSkill::LeapHangDrawsWithinMetresStat = TEXT("leap_hang_draws_within_metres");
const TCHAR* UCataclysmMovementSkill::LeapHangDrawsMetresPerSecondStat = TEXT("leap_hang_draws_metres_per_second");

bool UCataclysmMovementSkill::BeginTheHang(const FVector& From, const FVector& To)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float Seconds = WornRowStat(LeapHeldHangSecondsStat);
	if (!Self || !World || Seconds <= 0.0f || bFreeRepeat || bHanging || Params.MovementMode != ECataclysmMovementMode::Leap)
	{
		return false;
	}
	bHanging = true;
	HoldTheBlowBack();
	FlightStart = From;
	// OVER THE POINT AT ONCE, by the move every leap makes: a wall stops it and a body does not.
	PassThroughEnemies(true);
	UCataclysmMovement::MoveWithoutSticking(Self, To - Self->GetActorLocation());
	PassThroughEnemies(false);
	LetOtherBodiesPass(true);
	if (const ACharacter* Character = Cast<ACharacter>(Self); Character && Character->GetCharacterMovement())
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
	}
	// SEEN TO LEAP THERE, AS ANY LEAP OF A PLAYER'S OWN BODY IS, and drawn as it leaves, so its fall draws only the landing.
	bFlightIsDrawn = true;
	DrawTheDeparture(From, Self->GetActorLocation());
	if (ACataclysmPlayerCharacter* const Leaper = Cast<ACataclysmPlayerCharacter>(Self); Leaper && TakesTimeInTheAir())
	{
		Leaper->FlyTheBodyHereFrom(From, ScaledByAttackSpeed(LeapSeconds), LeapHighestCm);
	}
	HangDraws = ACataclysmGroundZone::SpawnPull(Self, Self->GetActorLocation(), AreaFromWornRowsCm(LeapHangDrawsWithinMetresStat),
												Seconds, WornRowStat(LeapHangDrawsMetresPerSecondStat) * 100.0f, /*bSeen=*/true);
	World->GetTimerManager().SetTimer(HangTimer, this, &UCataclysmMovementSkill::FallFromTheHang, Seconds, /*bLoop=*/false);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' hangs %s over the point for up to %.1f seconds."), *SkillName, *GetNameSafe(Self),
		   Seconds);
	return true;
}

void UCataclysmMovementSkill::StopHanging()
{
	if (!bHanging)
	{
		return;
	}
	bHanging = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HangTimer);
	}
	if (ACataclysmGroundZone* Draws = HangDraws.Get())
	{
		Draws->Destroy();
	}
	HangDraws.Reset();
	// LET GO BEFORE THE BODY WAS THERE: it is now.
	if (ACataclysmPlayerCharacter* const Leaper = Cast<ACataclysmPlayerCharacter>(Avatar()))
	{
		Leaper->LandTheBody();
	}
	LetOtherBodiesPass(false);
	if (!bEndsWhereItStands)
	{
		StepOutOfEnemies(FlightStart);
	}
}

void UCataclysmMovementSkill::FallFromTheHang()
{
	if (!bHanging || !IsActive())
	{
		return;
	}
	StopHanging();
	// ITS LANDING: the use again, neither committing nor paying, from `FlightStart` to here, as a flight's.
	TGuardValue<bool> Landing(bLandingFromTheFlight, true);
	ActivateAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), nullptr);
	TheHeldBlowIsOut();
}

const TCHAR* UCataclysmMovementSkill::BlinkHeldUnderSecondsStat = TEXT("blink_held_under_seconds");
const TCHAR* UCataclysmMovementSkill::BlinkHeldUnderPercentPerSecondStat = TEXT("blink_held_under_percent_per_second");

bool UCataclysmMovementSkill::GoUnder()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float Seconds = WornRowStat(BlinkHeldUnderSecondsStat);
	if (!Self || !World || Seconds <= 0.0f || bFreeRepeat || Params.MovementMode != ECataclysmMovementMode::Blink)
	{
		return false;
	}
	// WHOM IT TAKES ALONG, FOUND BEFORE ANYBODY IS OUT OF REACH, by the test `CarryEnemiesTo` makes.
	TArray<AActor*> Beside =
		UCataclysmTargeting::FindEnemiesInSphere(World, Self, Self->GetActorLocation(), ScaledRadiusCm());
	bUnderTheFloor = true;
	HoldTheBlowBack();
	// SEEN GOING DOWN BEFORE IT IS HIDDEN, because the body that sinks is a copy of it, toward where it would come up now.
	const FVector WouldComeUp = WhereItWouldComeUp();
	DrawItsOwnEffects(ECataclysmVisualMoment::Leave, Self->GetActorLocation(), WouldComeUp, Self);
	ShowsWhereItComesUp = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Under,
																WouldComeUp, ScaledRadiusCm());
	if (!ShowsWhereItComesUp.IsEmpty())
	{
		FTimerManagerTimerParameters EachFrame;
		EachFrame.bLoop = true;
		EachFrame.bMaxOncePerFrame = true;
		World->GetTimerManager().SetTimer(UnderFollowsTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			FCataclysmSkillVisuals::MoveStanding(ShowsWhereItComesUp, WhereItWouldComeUp());
		}), 0.001f, EachFrame);
	}
	HideUntouchable();
	LetOtherBodiesPass(true);
	if (const ACharacter* Character = Cast<ACharacter>(Self); Character && Character->GetCharacterMovement())
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
	}
	for (AActor* Each : Beside)
	{
		const ACataclysmCharacterBase* const Body = Cast<ACataclysmCharacterBase>(Each);
		UCataclysmAbilitySystemComponent* const Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Each));
		if (!Params.bTakesEnemiesAlong || !Theirs || !CanBeRelocatedByARow(Each) || (Body && Body->NothingMovesIt())
			|| Theirs->HeldUnderTheFloorBy.IsValid() || UCataclysmSkillEffects::IsUntargetable(Each))
		{
			continue;
		}
		FHeldUnder& Held = HeldUnder.AddDefaulted_GetRef();
		Held.Who = Each;
		Theirs->HeldUnderTheFloorBy = this;
		Theirs->AddLooseGameplayTag(UCataclysmSkillEffects::UntargetableTag());
		Each->SetActorHiddenInGame(true);
		if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Each->GetRootComponent()))
		{
			Held.MetPawnsWith = Root->GetCollisionResponseToChannel(ECC_Pawn);
			Root->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		}
	}
	WentUnderAtSeconds = World->GetTimeSeconds();
	UnderDealtForSeconds = 0.0;
	World->GetTimerManager().SetTimer(UnderHurtsTimer, this, &UCataclysmMovementSkill::HurtThoseUnder, UnderHurtsEverySeconds,
									  /*bLoop=*/true);
	World->GetTimerManager().SetTimer(UnderTimer, this, &UCataclysmMovementSkill::ComeUp, Seconds, /*bLoop=*/false);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' took %s and %d enemies under the floor for up to %.1f seconds."), *SkillName,
		   *GetNameSafe(Self), HeldUnder.Num(), Seconds);
	return true;
}

FVector UCataclysmMovementSkill::WhereItWouldComeUp() const
{
	const AActor* const Self = Avatar();
	const UWorld* const World = GetWorld();
	if (!Self || !World)
	{
		return FVector::ZeroVector;
	}
	const FVector From = Self->GetActorLocation();
	const FVector To = ConditionalDestination(From);
	// A WALL STOPS THE BLINK, so it stops this too, a body's width before it. ALONG ONE LINE AT THE HEIGHT OF THE BODY'S MIDDLE, which is near
	// enough for a sign on the floor: the move itself sweeps the whole body.
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmWhereItWouldComeUp), /*bInTraceComplex=*/false, Self);
	if (!World->LineTraceSingleByObjectType(Wall, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return To;
	}
	const FVector Way = To - From;
	return From + Way.GetSafeNormal() * FMath::Max(0.0, Wall.Distance - Self->GetSimpleCollisionRadius());
}

void UCataclysmMovementSkill::HurtThoseUnder()
{
	AActor* Self = Avatar();
	const UWorld* World = GetWorld();
	if (!Self || !World || !bUnderTheFloor)
	{
		return;
	}
	// FOR THE TIME SINCE THE LAST, so a key let go between two pays for what has passed and no more than the row's seconds.
	const double Under = FMath::Min(static_cast<double>(World->GetTimeSeconds()) - WentUnderAtSeconds,
									static_cast<double>(WornRowStat(BlinkHeldUnderSecondsStat)));
	const float Percent =
		static_cast<float>(Under - UnderDealtForSeconds) * WornRowStat(BlinkHeldUnderPercentPerSecondStat);
	UnderDealtForSeconds = FMath::Max(UnderDealtForSeconds, Under);
	if (Percent <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	FCataclysmHitDelivery Delivery = FCataclysmHitDelivery::NotAHit(FName(*SkillName));
	Delivery.Skill = this;
	Delivery.UseNumber = UseNumber;
	Delivery.IncreasedDamageSpentPercent = LastNextUseIncreasePercent;
	Delivery.DamageMultiplierSpent = LastNextUseMoreMultiplier;
	for (int32 Index = HeldUnder.Num() - 1; Index >= 0 && HeldUnder.IsValidIndex(Index); --Index)
	{
		AActor* const Each = HeldUnder[Index].Who.Get();
		UAbilitySystemComponent* const Theirs = UCataclysmTargeting::AbilitySystemOf(Each);
		if (!Theirs)
		{
			HeldUnder.RemoveAt(Index);
			continue;
		}
		// WHAT KEEPS EVERYTHING ELSE AWAY FROM IT IS OFF FOR THIS BLOW ALONE: `ApplyHit` strikes nobody untargetable.
		Theirs->RemoveLooseGameplayTag(UCataclysmSkillEffects::UntargetableTag());
		UCataclysmSkillEffects::ApplyHit(Self, Each, Percent, SkillTags, Delivery);
		if (IsValid(Each) && bUnderTheFloor)
		{
			Theirs->AddLooseGameplayTag(UCataclysmSkillEffects::UntargetableTag());
		}
		// ONE THAT DIED IS SEEN AGAIN, dead.
		if (HeldUnder.IsValidIndex(Index) && (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each) || AtNoHealth(Each)))
		{
			LetUp(HeldUnder[Index]);
			HeldUnder.RemoveAt(Index);
		}
	}
}

void UCataclysmMovementSkill::LetUp(FHeldUnder& Each)
{
	AActor* const Who = Each.Who.Get();
	UCataclysmAbilitySystemComponent* const Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
	if (!Who || !Theirs)
	{
		return;
	}
	Theirs->HeldUnderTheFloorBy.Reset();
	Theirs->RemoveLooseGameplayTag(UCataclysmSkillEffects::UntargetableTag());
	Who->SetActorHiddenInGame(false);
	if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Who->GetRootComponent()))
	{
		Root->SetCollisionResponseToChannel(ECC_Pawn, Each.MetPawnsWith);
	}
}

void UCataclysmMovementSkill::BringEverybodyUp()
{
	if (!bUnderTheFloor)
	{
		return;
	}
	bUnderTheFloor = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UnderTimer);
		World->GetTimerManager().ClearTimer(UnderHurtsTimer);
		World->GetTimerManager().ClearTimer(UnderFollowsTimer);
	}
	FCataclysmSkillVisuals::EndLasting(ShowsWhereItComesUp);
	for (FHeldUnder& Each : HeldUnder)
	{
		LetUp(Each);
	}
	HeldUnder.Reset();
	LetOtherBodiesPass(false);
	RiseFromTheSink();
}

void UCataclysmMovementSkill::ComeUp()
{
	if (!bUnderTheFloor || !IsActive())
	{
		return;
	}
	HurtThoseUnder();
	// WHAT IT KILLED MAY HAVE ENDED THE USE.
	if (!bUnderTheFloor || !IsActive())
	{
		return;
	}
	BringEverybodyUp();
	// THE BLINK ITSELF, from here to the aim now: the use again, neither committing nor paying.
	TGuardValue<bool> Up(bComingUp, true);
	ActivateAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), nullptr);
	TheHeldBlowIsOut();
}

void UCataclysmMovementSkill::InputReleased(const FGameplayAbilitySpecHandle Handle,
											const FGameplayAbilityActorInfo* ActorInfo,
											const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);
	bKeyCameUpInTheAir |= bInTheAir;
	if (bSunk)
	{
		BurstFromTheSink();
	}
	if (bInside)
	{
		ComeOut();
		return;
	}
	if (bHanging)
	{
		FallFromTheHang();
		return;
	}
	if (bUnderTheFloor)
	{
		ComeUp();
		return;
	}
	// A LEAP'S RETURN WINDOW COUNTS ONLY A PRESS MADE AFTER THIS. See `InputPressed`.
	if (bMayReturn)
	{
		bKeyReleasedSinceTheLeap = true;
	}
	// AND A HELD CHAIN OF RUSHES ENDS WITH THE RUSH IT HAS MADE (DTH-FST-M-1, 2026-12-14).
	if (bRushKeyHeld)
	{
		bRushKeyHeld = false;
		if (UWorld* World = GetWorld(); World && World->GetTimerManager().IsTimerActive(RushTimer))
		{
			World->GetTimerManager().ClearTimer(RushTimer);
			UE_LOG(LogCataclysm, Log, TEXT("'%s' let go after %d rushes."), *SkillName, RushesMade);
			EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		}
	}
}

void UCataclysmMovementSkill::BurstFromTheSink()
{
	if (!bSunk || !IsActive())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SinkTimer);
	}
	bSunk = false;
	RiseFromTheSink();
	UE_LOG(LogCataclysm, Log, TEXT("'%s' burst %s out of the ground."), *SkillName, *GetNameSafe(Avatar()));

	// THE LEAP'S OWN USE, LANDING WHERE IT BEGAN: committed now (Q15), and resolved as every landing is.
	bBurstingFromTheSink = true;
	ActivateAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), nullptr);
	bBurstingFromTheSink = false;
	TheHeldBlowIsOut();
}

void UCataclysmMovementSkill::RiseFromTheSink()
{
	AActor* Self = Avatar();
	if (Self)
	{
		Self->SetActorHiddenInGame(false);
	}
	// TOUCHABLE AGAIN, by taking back the one loose tag the sink added. An untargetable another source granted, before
	// the sink or during it, is a timed effect of its own and runs on.
	UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(Self);
	if (bSinkMadeUntargetable && Mine)
	{
		Mine->RemoveLooseGameplayTag(UCataclysmSkillEffects::UntargetableTag());
	}
	bSinkMadeUntargetable = false;
}

FVector UCataclysmMovementSkill::AdvanceDirectionFor(const AActor* Who)
{
	const UCataclysmMovementSkill* Running = RunningAdvanceOn(Who);
	return Running ? Running->Advance : FVector::ZeroVector;
}

const TCHAR* UCataclysmMovementSkill::FlickerChainReachMetresStat = TEXT("flicker_chain_reach_metres");
const TCHAR* UCataclysmMovementSkill::FlickerChainStepsStat = TEXT("flicker_chain_steps");

float UCataclysmMovementSkill::ChainReachCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the rows name Veilstep's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(FlickerChainReachMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

int32 UCataclysmMovementSkill::ChainSteps() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0, FMath::RoundToInt(Mine->StatForSkill(FName(FlickerChainStepsStat), SkillTags, 0.0f)))
				: 0;
}

bool UCataclysmMovementSkill::ChainsFromEnemyToEnemy() const
{
	return Params.MovementMode == ECataclysmMovementMode::Flicker && ChainReachCm() > 0.0f && ChainSteps() > 0;
}

AActor* UCataclysmMovementSkill::NearestUnchained(const FVector& Around, float ReachCm) const
{
	AActor* Nearest = nullptr;
	double NearestSquared = TNumericLimits<double>::Max();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Avatar(), Around, ReachCm))
	{
		// NOR ONE BEHIND A WALL FROM WHERE THE MOVER STANDS, as an ordinary flicker passes it over. 2026-12-22.
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || ChainStruck.Contains(Enemy)
			|| !UCataclysmMovement::CanSee(Avatar(), Enemy))
		{
			continue;
		}
		const double Squared = FVector::DistSquared2D(Around, Enemy->GetActorLocation());
		if (Squared < NearestSquared)
		{
			NearestSquared = Squared;
			Nearest = Enemy;
		}
	}
	return Nearest;
}

void UCataclysmMovementSkill::BeginTheChain(const FVector& Start)
{
	AActor* Self = Avatar();
	ChainStruck.Reset();
	ChainStepsLeft = ChainSteps();
	Arrivals = 0;
	EnemiesHit = 0;
	ArrivedAt = Start;

	// THE FIRST ENEMY: THE ONE SHADOW STEP AIMS IT AT, when that row is worn and finds one, so the two combine (ruled
	// 2026-12-13: the step row sets where the chain starts and this one what it is); otherwise the nearest within the
	// move's own range, Veilstep's 12 metres.
	AActor* First = Self ? UCataclysmShadowImages::ShadowStepTarget(Self, AimPoint(), SkillTags) : nullptr;
	ChainNext = First ? First : NearestUnchained(Start, ScaledRangeCm());

	ChainOnce();

	// A CHAIN ENDED BY ITS OWN FIRST STEP MAKES NO MORE, for the reason the circling flicker gives.
	if (!IsActive())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		// IN THE FLICKER'S OWN TIMER, which `EndAbility` clears by name. THE SAME STEPS SOONER WITH MORE ATTACK SPEED,
		// read once here (attack speed's intervals).
		SecondsBetweenArrivals = ScaledByAttackSpeed(SecondsPerChainStep);
		World->GetTimerManager().SetTimer(FlickerTimer, this, &UCataclysmMovementSkill::ChainOnce,
										  SecondsBetweenArrivals, /*bLoop=*/true,
										  /*InFirstDelay=*/SecondsBetweenArrivals);
	}
}

float UCataclysmMovementSkill::ScaledByAttackSpeed(float Stated) const
{
	return UCataclysmBasicAttack::ScaledInterval(
		Stated,
		UCataclysmBasicAttack::AttackSpeedRatioFor(
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()), SkillTagsForStats(),
			Avatar()));
}

void UCataclysmMovementSkill::ChainOnce()
{
	AActor* Self = Avatar();
	AActor* Next = ChainNext.Get();
	if (!Self || !IsValid(Next) || UCataclysmSkillEffects::IsDead(Next) || ChainStepsLeft <= 0)
	{
		// NOTHING LEFT TO STEP TO: the use ends, and with it the wait it kept the other skills in.
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		return;
	}

	// BEHIND IT, AS SHADOW STEP PUTS THE MOVER, AND NOTED ONCE AS AN INSTANT MOVE.
	const FVector SelfWas = Self->GetActorLocation();
	const FVector EnemyAt = Next->GetActorLocation();
	UCataclysmMovement::PlaceBehind(Self, Next);
	ArrivedAt = Self->GetActorLocation();
	UCataclysmMovement::NoteRelocatedInstantly(Self, SelfWas);
	++Arrivals;
	++EnemiesHit;
	--ChainStepsLeft;
	ChainStruck.Add(Next);

	// AND STRUCK FOR THE SKILL'S OWN FIGURE, as a flicker's arrival strikes; Veilstep's `RearHits=1` makes it a rear hit.
	TArray<AActor*> One;
	One.Add(Next);
	HitScaled(One, TArray<AActor*>());
	LayTheRowsEffectsOn(One);
	if (!IsActive())
	{
		return;
	}

	// THE NEXT: the nearest living enemy not yet struck within the reach of the one just struck, measured from where it
	// stood when struck, so a shove does not move the search.
	ChainNext = ChainStepsLeft > 0 ? NearestUnchained(EnemyAt, ChainReachCm()) : nullptr;
	if (!ChainNext.IsValid())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

const TCHAR* UCataclysmMovementSkill::MovementLeapChainReachMetresStat = TEXT("movement_leap_chain_reach_metres");
const TCHAR* UCataclysmMovementSkill::MovementLeapChainLeapsStat = TEXT("movement_leap_chain_leaps");

float UCataclysmMovementSkill::LeapChainReachCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the rows name Savage Leap's tag set.
	return FMath::Max(0.0f, WornRowStat(MovementLeapChainReachMetresStat)) * 100.0f;
}

int32 UCataclysmMovementSkill::LeapChainLeaps() const
{
	return FMath::Max(0, FMath::RoundToInt(WornRowStat(MovementLeapChainLeapsStat)));
}

bool UCataclysmMovementSkill::LeapsOnFromEnemyToEnemy() const
{
	// A LEAP, OR A CHARGE THAT ARRIVES ONCE (Flashpoint, 2026-12-21). A walked charge has no arrival to go on from.
	const bool bArrivesOnce = Params.MovementMode == ECataclysmMovementMode::Leap
		|| (Params.MovementMode == ECataclysmMovementMode::Charge && Params.Duration <= 0.0f);
	return bArrivesOnce && LeapChainReachCm() > 0.0f && LeapChainLeaps() > 0;
}

AActor* UCataclysmMovementSkill::NextToLeapTo() const
{
	const AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}
	// THE NEAREST LIVING ENEMY WITHIN REACH OF WHERE THE CASTER STANDS, NO SLAM OF THIS USE HAS STRUCK, unless the skill
	// can shotgun (ruled 2026-12-19). AND NEVER THE ONE JUST SLAMMED, which the caster stands at: "leaps again" is a
	// leap (overruled 2026-12-19), so with `can_shotgun` an enemy an EARLIER slam struck may be leapt to again, A, B, A,
	// and the one just slammed may not, A, A.
	// AND ONLY A BURNING ONE FOR A SKILL THAT GOES ONLY TO BURNING ENEMIES: "the next burning enemy" (Flashpoint's skill
	// enchantment, DEM-SW-M-1, 2026-12-21), by the condition its own first dart asks.
	// AND NEVER ONE BEHIND A WALL, because the game chooses it and not the player. 2026-12-22.
	const bool bOnlyBurning = RequiresCondition(TEXT("Burning"));
	const bool bAnyEnemy = CanShotgun();
	const AActor* JustSlammed = LeptFrom.Get();
	const FVector Here = Self->GetActorLocation();
	AActor* Nearest = nullptr;
	double NearestSquared = TNumericLimits<double>::Max();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Here, LeapChainReachCm()))
	{
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || Enemy == JustSlammed
			|| (!bAnyEnemy && SlammedThisUse.Contains(Enemy))
			|| (bOnlyBurning && !UCataclysmSkillEffects::HasTag(Enemy, UCataclysmSkillEffects::BurnTag()))
			|| !UCataclysmMovement::CanSee(Self, Enemy))
		{
			continue;
		}
		const double Squared = FVector::DistSquared2D(Here, Enemy->GetActorLocation());
		if (Squared < NearestSquared)
		{
			NearestSquared = Squared;
			Nearest = Enemy;
		}
	}
	return Nearest;
}

bool UCataclysmMovementSkill::BeginTheLeapChain(const TArray<AActor*>& FirstSlam)
{
	LeapsChained = 0;
	SlammedThisUse.Reset();
	LeapChainLeft = 0;
	UWorld* World = GetWorld();
	if (!World || !LeapsOnFromEnemyToEnemy() || !IsActive())
	{
		return false;
	}
	// THE ONE JUST SLAMMED, after the landing: the enemy its slam struck nearest where the caster landed, the one it
	// stands at. See `NextToLeapTo`.
	LeptFrom.Reset();
	double LeptFromSquared = TNumericLimits<double>::Max();
	for (AActor* One : FirstSlam)
	{
		SlammedThisUse.AddUnique(One);
		const double Squared = IsValid(One) ? FVector::DistSquared2D(ArrivedAt, One->GetActorLocation())
											: TNumericLimits<double>::Max();
		if (Squared < LeptFromSquared)
		{
			LeptFromSquared = Squared;
			LeptFrom = One;
		}
	}
	LeapChainLeft = LeapChainLeaps();

	// NO ENEMY IN REACH: the landing stands as it does without the rows (ruled 2026-12-19).
	if (!NextToLeapTo())
	{
		UE_LOG(LogCataclysm, Log, TEXT("'%s' found no enemy within %.0fcm to go on to."), *SkillName,
			   LeapChainReachCm());
		return false;
	}

	// IN THE FLICKER'S OWN TIMER, which `EndAbility` clears by name, as a chained flicker's: a leap is never a flicker.
	// THE SAME LEAPS SOONER WITH MORE ATTACK SPEED, read once here, as a chain's steps are.
	SecondsBetweenArrivals = ScaledByAttackSpeed(SecondsPerChainedLeap);
	World->GetTimerManager().SetTimer(FlickerTimer, this, &UCataclysmMovementSkill::LeapOnOnce, SecondsBetweenArrivals,
									  /*bLoop=*/true, /*InFirstDelay=*/SecondsBetweenArrivals);
	return true;
}

void UCataclysmMovementSkill::LeapOnOnce()
{
	AActor* Self = Avatar();
	AActor* Next = LeapChainLeft > 0 ? NextToLeapTo() : nullptr;
	if (!Self || !Next)
	{
		// NOTHING LEFT TO LEAP TO: the use ends where it stands, and with it the wait it kept the other skills in.
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		return;
	}

	// A CHARGE GOES ON AS IT ARRIVED, along a line and not over it (Flashpoint's skill enchantment, DEM-SW-M-1, 2026-12-21).
	if (Params.MovementMode == ECataclysmMovementMode::Charge)
	{
		DartOnTo(Next);
		if (IsActive() && LeapChainLeft <= 0)
		{
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		}
		return;
	}

	// TO IT, THROUGH ENEMY BODIES AS THE LEAP'S OWN MOVE PASSES THEM, AND OUT OF ANY IT ENDS INSIDE: beside it.
	const FVector SelfWas = Self->GetActorLocation();
	FVector To = Next->GetActorLocation();
	To.Z = SelfWas.Z;
	PassThroughEnemies(true);
	const bool bStoppedByAWall = UCataclysmMovement::MoveWithoutSticking(Self, To - SelfWas);
	PassThroughEnemies(false);
	StepOutOfEnemies(SelfWas);
	ArrivedAt = Self->GetActorLocation();
	--LeapChainLeft;
	++LeapsChained;
	LeptFrom = Next;
	// SEEN AS THE FIRST LEAP IS: where it left, the way, and where it lands.
	DrawTheDeparture(SelfWas, ArrivedAt);
	DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, ArrivedAt, ArrivedAt, Self);
	MakeItsOwnMovement(ECataclysmMovementPart::End);

	// THE SLAM: the leap's own radius where it landed, at 70% of the first slam's figure, leaving out what an earlier slam
	// of this use struck unless the skill can shotgun. THE ENEMY IT LEAPT TO IS SLAMMED whether or not the circle reaches
	// its centre, as a vaulted enemy is, UNLESS A WALL STOPPED THE LEAP BEFORE IT: then the circle alone says who is
	// struck (2026-12-21, as `ActivateAbility` says).
	const FVector SlamsAt = GatherBeforeTheStrike(ArrivedAt);
	TArray<AActor*> Slammed =
		UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, SlamsAt, ScaledRadiusCm(), Params.MaxTargets);
	if (!bStoppedByAWall)
	{
		Slammed.AddUnique(Next);
	}
	if (!CanShotgun())
	{
		Slammed.RemoveAll([this, Next](const AActor* One)
		{
			return One != Next && SlammedThisUse.Contains(One);
		});
	}
	const TArray<TWeakObjectPtr<AActor>> SlammedBefore(SlammedThisUse);
	for (AActor* One : Slammed)
	{
		SlammedThisUse.AddUnique(One);
	}
	EnemiesHit += Slammed.Num();
	const bool bBegan = BeginAttackOn(Slammed);
	{
		const float SlamPercent = PercentHitScaledGivesAnAlly(TArray<AActor*>()) * ChainedSlamShare;
		FCataclysmAreaStrike SlammingHere(*this, AreaFor(SlamsAt, ScaledRadiusCm(), Params.MaxTargets), SlamPercent,
										  Params.MaxTargets);
		SlammingHere.MayNotStrike = [this, &SlammedBefore](AActor* One)
		{
			if (!CanShotgun() && SlammedBefore.Contains(One))
			{
				return true;
			}
			SlammedThisUse.AddUnique(One);
			return false;
		};
		HitTargets(Slammed, SlamPercent);
		if (bBegan)
		{
			EndAttack();
		}
	}
	// AND WHOM IT LANDED ON SHOWS IT, with what holds it there.
	DrawOnWhomItLanded(Slammed, SlamsAt);
	LayTheRowsEffectsOn(Slammed);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' leapt on to %s and slammed %d (%d leaps left)."), *SkillName,
		   *GetNameSafe(Next), Slammed.Num(), LeapChainLeft);
	if (!IsActive())
	{
		return;
	}
	if (LeapChainLeft <= 0)
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UCataclysmMovementSkill::DartOnTo(AActor* Next)
{
	AActor* Self = Avatar();
	if (!Self || !IsValid(Next))
	{
		return;
	}

	// THE MOVE, THROUGH ENEMY BODIES, AND OUT OF ANY IT ENDS INSIDE. The enemy just struck usually stands between.
	const FVector SelfWas = Self->GetActorLocation();
	FVector To = Next->GetActorLocation();
	To.Z = SelfWas.Z;
	PassThroughEnemies(true);
	const bool bStoppedByAWall = UCataclysmMovement::MoveWithoutSticking(Self, To - SelfWas);
	PassThroughEnemies(false);
	StepOutOfEnemies(SelfWas);
	ArrivedAt = Self->GetActorLocation();

	// WHO STANDS BY THE LINE TO IT, as the first arrival's are found (`ActivateAbility`): every enemy within the
	// skill's radius of the line, leaving out what an earlier burst of this use struck unless the skill can shotgun.
	// THE ENEMY IT DARTS TO IS STRUCK whatever the search answers. And the allies on it, when a row strikes allies too.
	// A WALL THAT STOPPED IT ENDS THE LINE WHERE IT STOPPED (2026-12-21): then the search alone says who is struck.
	if (bStoppedByAWall)
	{
		To = ArrivedAt;
	}
	TArray<AActor*> Struck =
		UCataclysmTargeting::FindEnemiesInLine(GetWorld(), Self, SelfWas, To, ScaledRadiusCm(), Params.MaxTargets);
	if (!bStoppedByAWall)
	{
		Struck.AddUnique(Next);
	}
	if (!CanShotgun())
	{
		Struck.RemoveAll([this, Next](const AActor* One)
		{
			return One != Next && SlammedThisUse.Contains(One);
		});
	}
	const TArray<AActor*> Allies = AreaShareOnAlliesPercent() > 0.0f
		? UCataclysmAreaShareOnAllies::AlliesInLine(GetWorld(), Self, SelfWas, To, ScaledRadiusCm())
		: TArray<AActor*>();
	--LeapChainLeft;
	++LeapsChained;
	LeptFrom = Next;
	for (AActor* One : Struck)
	{
		SlammedThisUse.AddUnique(One);
	}
	EnemiesHit += Struck.Num();

	// THE ARRIVAL'S BLOW, IN THE FIRST ARRIVAL'S ORDER: the fires go out, the blow lands at its full figure and lights what
	// it struck, and the row's named effects are laid. See `ActivateAbility`, which says why in that order.
	const TArray<AActor*> Consumed = ConsumeBurnFrom(Struck);
	KnockAsideAlong(SelfWas, To);
	HitScaledAsACharge(Struck, Consumed, static_cast<float>(FVector::Dist2D(SelfWas, ArrivedAt)), Allies);
	StopKnockingAside();
	IgniteAroundConsumed(Consumed);
	LayTheRowsEffectsOn(Struck);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' carried on to %s and struck %d (%d more to go)."), *SkillName, *GetNameSafe(Next),
		   Struck.Num(), LeapChainLeft);
}

const TCHAR* UCataclysmMovementSkill::MovementSendsAWaveStat = TEXT("movement_sends_a_wave");

bool UCataclysmMovementSkill::SendsAWave() const
{
	if (Params.MovementMode != ECataclysmMovementMode::Charge)
	{
		return false;
	}
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Cinder Rush's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(MovementSendsAWaveStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmMovementSkill::SendTheWave(const FVector& Start)
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}

	// ALONG THE FLAT AIM, TAKEN ONCE, as the walked charge takes it (`BeginAdvance`), and as far as the charge would
	// walk: "a 10 meter wave" is Cinder Rush's own `Range=10`.
	const float RangeCm = ScaledRangeCm();
	FVector Along = AimedPointWithin(RangeCm) - Start;
	Along.Z = 0.0f;
	Along = Along.GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		Along = AimDirection();
	}
	const FVector From = CastOrigin();
	const FVector To = From + Along * RangeCm;

	// AT THE CHARGE'S OWN SPEED: the 10 metres in Cinder Rush's 1.1 seconds. A row stating no duration sends it in one
	// second, a judgement of the building session for a case no designed row has.
	const float Seconds = Params.Duration > 0.0f ? Params.Duration : 1.0f;

	// THE LINE IT KNOCKS ASIDE FROM, until it finishes (`ApplyKnockbackTo`).
	bKnocksAsideFromALine = true;
	KnockAsideLineFrom = From;
	KnockAsideLineTo = To;

	// THROUGH EVERY ENEMY, AS WIDE AS THE CHARGE, PRICED AS ITS BLOW: this skill is the firing skill, so each enemy it
	// passes is struck for the charge's own figure, burned by the row's `Burn=1` as a designed burn (every one, "100%
	// burn chance"), and shoved by its `Knockback` (`LayWhatALandedShotCarries`). NOT RETURNING, and drawn as the shot's
	// own effect.
	ACataclysmProjectile* Wave = ACataclysmProjectile::Fire(
		Self, From, To, ScaledRadiusCm(), RangeCm / Seconds, UCataclysmProjectileSkill::PierceAllCount,
		/*bInReturns=*/false, ScaledDamagePercent(0.0f), SkillTags, Params.bBurns, /*InBodyMesh=*/nullptr,
		/*InFlightSeconds=*/0.0f, CritChancePercent, LastHealthCostPercentOfMaximum, /*InFiringSkill=*/this);
	LastWave = Wave;
	if (!Wave)
	{
		bKnocksAsideFromALine = false;
		return;
	}
	FCataclysmSkillVisuals::BeginFlight(Self, *Wave, LooksAs(), TypeItsEffectsAreDrawnAs(), Wave->BodyRadiusCm, CastingDevice() != nullptr);
	// IT GOES OFF IN NO RADIUS WHERE IT STOPS: a wave states none.
	Wave->bDetonatesWhenItStops = false;
	Wave->OnFinished.AddUObject(this, &UCataclysmMovementSkill::WaveFinished);

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' sent its rush ahead as a wave, %.0fcm in %.1f seconds."), *SkillName,
		   RangeCm, Seconds);
}

const TCHAR* UCataclysmMovementSkill::MovementPloughsStat = TEXT("movement_ploughs");

const TCHAR* UCataclysmMovementSkill::MovementFissureMetresStat = TEXT("movement_fissure_metres");

float UCataclysmMovementSkill::FissureCm() const
{
	if (Params.MovementMode != ECataclysmMovementMode::Leap)
	{
		return 0.0f;
	}
	// ASKED WITH THE SKILL'S OWN TAGS, as `Ploughs` asks: the row names Pale Vault's tag set. A sum of the rows.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(MovementFissureMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

void UCataclysmMovementSkill::StrikeTheFissure(const FVector& From, const FVector& Landed,
											   const TArray<AActor*>& LandingStruck)
{
	const float LengthCm = FissureCm();
	AActor* Self = Avatar();
	if (LengthCm <= 0.0f || !Self)
	{
		return;
	}

	// "IN THE DIRECTION YOU VAULTED": where it went from where it began, on the floor. A leap stopped at once by a wall
	// went nowhere, and then the way the character faces is the nearest thing to the way it vaulted.
	FVector Way = Landed - From;
	Way.Z = 0.0f;
	if (Way.SizeSquared() < 1.0f)
	{
		Way = Self->GetActorForwardVector();
		Way.Z = 0.0f;
	}
	Way = Way.GetSafeNormal();
	if (Way.IsNearlyZero())
	{
		return;
	}

	// THE WHOLE FISSURE IS THE ROW'S LENGTH, ROUNDED ENDS AND ALL. The search (`FindEnemiesInLine`) strikes within the
	// half-width of the segment, its ends included, so a segment the row's length long would reach a half-width past
	// it at each end: the Unreal test measured an enemy 9 m on struck by an 8 m row (2026-12-19). So the segment begins
	// a half-width on from the landing and ends a half-width short, as Molten Cleave's forward line does
	// (`UCataclysmStrikeSkill::LeaveStrikeGround`, `LineCm = Max(0, Forward - 2 * HalfWidth)`); a row shorter than the
	// width is a round patch a half-width on.
	const float HalfWidthCm = PloughPathHalfWidthCm * AreaOfEffectMultiplier();
	LastFissureFrom = Landed + Way * HalfWidthCm;
	LastFissureTo = LastFissureFrom + Way * FMath::Max(0.0f, LengthCm - 2.0f * HalfWidthCm);

	// THE LANDING'S OWN TARGETS ARE LEFT OUT, the once-per-target-per-use default the plough also keeps (ruled
	// 2026-12-13), UNLESS THE SKILL CAN SHOTGUN: the owner ruled that the shotgun stat lifts that default at every
	// decision point (the coordinating session, 2026-12-19). The width is the plough's, widened by area of effect.
	HitTheLineOnce(LastFissureFrom, LastFissureTo, CanShotgun() ? TArray<AActor*>() : LandingStruck, HalfWidthCm,
				   FissurePercentOfWeaponDamage);
}

bool UCataclysmMovementSkill::Ploughs() const
{
	if (Params.MovementMode != ECataclysmMovementMode::Leap)
	{
		return false;
	}
	// ASKED WITH THE SKILL'S OWN TAGS, as `SendsAWave` asks: the row names Shockwave Leap's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(MovementPloughsStat), SkillTags, 0.0f) > 0.0f;
}

const TCHAR* UCataclysmMovementSkill::BlinkLeavesATearSecondsStat = TEXT("blink_leaves_a_tear_seconds");

void UCataclysmMovementSkill::LeaveATear(const FVector& Left, const FVector& Reached) const
{
	UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	AActor* Self = Avatar();
	const float Seconds = FromWornRows(BlinkLeavesATearSecondsStat);
	if (!Mine || !World || !Self || Seconds <= 0.0f || Params.MovementMode != ECataclysmMovementMode::Blink)
	{
		return;
	}
	const TSharedRef<FStandingArea> Tear = MakeShared<FStandingArea>();
	Tear->Caster = Self;
	Tear->EndsAtSeconds = World->GetTimeSeconds() + Seconds;
	Tear->WhoIsIn = [Left, Reached](AActor& By)
	{
		return UCataclysmTargeting::FindEnemiesInLine(By.GetWorld(), &By, Left, Reached, TearHalfWidthCm);
	};
	Tear->Does = [Silent = Params.SilenceSeconds, Skill = TWeakObjectPtr<const UCataclysmMovementSkill>(this),
				  Tags = SkillTags](AActor& By, AActor& Each)
	{
		UCataclysmSilence::ApplySilence(&By, &Each, Silent);
		SplinterBySkill(By, Each, Skill.Get(), Tags);
	};
	// WHO STANDS IN IT NOW IS TAKEN AT ONCE.
	Tear->Ask();
	FStandingArea::Stand(Tear, *Mine, *World);
}

const TCHAR* UCataclysmMovementSkill::MovementHaulsTheEnemyInStat = TEXT("movement_hauls_the_enemy_in");

bool UCataclysmMovementSkill::HaulsTheEnemyIn() const
{
	// ONLY A CHARGE THAT ARRIVES IN ONE MOVE, Reel's shape; asked with the skill's tags, so the row names Reel alone.
	return Params.MovementMode == ECataclysmMovementMode::Charge && Params.Duration <= 0.0f
		&& WornRowStat(MovementHaulsTheEnemyInStat) > 0.0f;
}

AActor* UCataclysmMovementSkill::EnemyToHaulIn(const FVector& Start) const
{
	const AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || !HaulsTheEnemyIn())
	{
		return nullptr;
	}

	// THE ENEMY NEAREST THE AIMED POINT, within the vault's tolerance of it and the skill's range of the caster: the
	// rule `EnemyToVaultOver` uses for "the enemy you aim at".
	const FVector Aim = AimPoint();
	const float RangeCm = ScaledRangeCm();
	AActor* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Aim, VaultAimToleranceCm))
	{
		if (UCataclysmSkillEffects::IsDead(Enemy) || FVector::Dist2D(Start, Enemy->GetActorLocation()) > RangeCm)
		{
			continue;
		}
		const double Cm = FVector::Dist2D(Aim, Enemy->GetActorLocation());
		if (Cm < NearestCm)
		{
			NearestCm = Cm;
			Nearest = Enemy;
		}
	}
	return Nearest;
}

void UCataclysmMovementSkill::HaulTheLineIn(const FVector& Start, AActor* Hauled)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || !Hauled)
	{
		return;
	}

	// THE LINE THE WHIP CROSSES, AS WIDE AS THE CHARGE'S OWN LINE, and the aimed enemy at its end. One search and one
	// blow, so each enemy is struck once.
	const FVector HauledStoodAt = Hauled->GetActorLocation();
	// THE BODY THROWS AND PULLS WHERE IT STANDS. What it pulls in is drawn as every pull is (`PullAndShowIt`).
	MakeItsOwnMovement(ECataclysmMovementPart::Again);
	TArray<AActor*> Targets = UCataclysmTargeting::FindEnemiesInLine(
		World, Self, Start, HauledStoodAt, ScaledRadiusCm(), Params.MaxTargets);
	Targets.AddUnique(Hauled);
	EnemiesHit = Targets.Num();

	// THE BLOW OF THE CHARGE, TOLD IT WENT NOWHERE: the caster did not move. Its landed blows lay the row's `Drag`,
	// which pulls toward where the caster stands, the whole way (`ApplyPull` with no stated distance), and `Burn=1`.
	const TArray<AActor*> Consumed = ConsumeBurnFrom(Targets);
	HitScaledAsACharge(Targets, Consumed, 0.0f);
	DrawOnWhomItLanded(Targets, Start);

	// AND A CHARGE WHOSE ROW HAULS NOTHING PULLS THE AIMED ENEMY ALONE, the whole way, through the same pull: Grapple's
	// skill enchantment (WAR-XB-M-1, accepted by the coordinating session 2026-12-19), "Aimed at an enemy, your Grapple
	// pulls the enemy to you instead". Grapple states no forced movement, so its line's blow moves nothing; the enemies
	// between are struck by it and stay where they stand, since the sentence pulls "the enemy". Reel's `Drag` has
	// already hauled everything it struck, so Reel is unchanged.
	if (!ForcedMovementNames(TEXT("Pull")) && !ForcedMovementNames(TEXT("Drag")) && IsValid(Hauled)
		&& !UCataclysmSkillEffects::IsDead(Hauled))
	{
		UCataclysmSkillEffects::ApplyPull(Self, Hauled, /*DistanceCm=*/0.0f);
	}

	// AND THE TRAP A ROW LEAVES AT THE POINT LEFT IS LEFT WHERE THE ENEMY STOOD, since the caster left nowhere (WAR-XB-M-1,
	// ruled 2026-12-19: "the trip mine is left where the enemy stood"). After the pull, so it was never in its way.
	if (Params.bLeavesTrapAtDeparture)
	{
		DepartureTrapLeft = LeaveTrapAt(HauledStoodAt);
	}

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' hauled %d in instead of moving."), *SkillName, Targets.Num());
}

const TCHAR* UCataclysmMovementSkill::MovementThrowsTheWeaponStat = TEXT("movement_throws_the_weapon");

bool UCataclysmMovementSkill::ThrowsTheWeapon() const
{
	if (Params.MovementMode != ECataclysmMovementMode::Leap)
	{
		return false;
	}
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Infernal Plunge's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(MovementThrowsTheWeaponStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmMovementSkill::ThrowTheWeapon()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}

	// WHERE THE LEAP WOULD LAND: the aimed point, within the skill's scaled range ("within 12 meters" is Infernal
	// Plunge's own 10 and the row's 20% increased range). FROM WHERE THE USE IS CAST.
	const FVector From = CastOrigin();
	const FVector To = AimedPointWithin(ScaledRangeCm());

	// LOBBED, at the arc Bolas's lob is given (`UCataclysmShapeParamRows::RowLobArcHeightFraction`, a 45 degree throw),
	// so it comes down where it was aimed whatever stands between. A judgement of the building session, 2026-12-13: the
	// proposal named Blood Pyre's 14 m a second, and a lob's time comes from its arc and not a speed. THE SPEED BELOW IS
	// READ ONLY FOR AN AIM AT THE CASTER'S FEET, where there is no ground to arc over and the shot lands at once.
	const float FlightSeconds = ACataclysmProjectile::LobFlightSecondsFor(
		UCataclysmShapeParamRows::RowLobArcHeightFraction, static_cast<float>(FVector::Dist2D(From, To)));

	// AS WIDE AS THE LEAP'S SLAM WHERE IT LANDS, PRICED AS ITS BLOW and burning as its `Burn=1` burns: a shot that does
	// not pierce strikes everything within its radius where it stops. This skill is the firing skill.
	ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
		Self, From, To, ScaledRadiusCm(), /*InSpeed=*/1400.0f, /*InPierce=*/0, /*bInReturns=*/false,
		ScaledDamagePercent(0.0f), SkillTags, Params.bBurns, /*InBodyMesh=*/nullptr, FlightSeconds, CritChancePercent,
		LastHealthCostPercentOfMaximum, /*InFiringSkill=*/this);
	LastThrownWeapon = Shot;
	if (!Shot)
	{
		return;
	}
	// IT GOES OVER EVERY ENEMY ON ITS WAY, as the leap did.
	Shot->bStrikesOnlyWhereItLands = true;
	// DRAWN AS THE WEAPON IN FLIGHT, and gone with the shot when it lands: nothing is left to pick up (ruled 2026-12-13).
	UCataclysmProjectileSkill::DrawTheWeaponThrownBy(Shot, SkillTags, SkillRow);
	FCataclysmSkillVisuals::BeginFlight(Self, *Shot, LooksAs(), TypeItsEffectsAreDrawnAs(), /*StrikesToEachSideCm=*/0.0f, CastingDevice() != nullptr);
	Shot->OnFinished.AddUObject(this, &UCataclysmMovementSkill::ThrownWeaponLanded);

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' threw its weapon %.0fcm instead of leaping, %.2f seconds in the air."),
		   *SkillName, FVector::Dist2D(From, To), FlightSeconds);
}

void UCataclysmMovementSkill::ThrownWeaponLanded(ACataclysmProjectile* Shot)
{
	if (!Shot)
	{
		return;
	}
	// "WITH THE SAME SLAM AND LAVA": the leap's own ground, where the weapon came down, and what bursts out as the user lands. AS HIGH AS
	// THE USER WOULD STAND THERE, because that effect is made for a body.
	if (const AActor* const Self = Avatar())
	{
		const FVector Down(Shot->GetActorLocation().X, Shot->GetActorLocation().Y, Self->GetActorLocation().Z);
		DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, Down, Down + (Down - Self->GetActorLocation()).GetSafeNormal2D());
	}
	LeaveGroundAt(Shot->GetActorLocation());
}

void UCataclysmMovementSkill::WaveFinished(ACataclysmProjectile* Wave)
{
	bKnocksAsideFromALine = false;
	if (!Wave)
	{
		return;
	}
	// "AND LEAVES THE SAME TRAIL": the charge's own ground, along the way the wave flew, which a Singularity Well may have
	// bent. Issue #3250.
	LeaveGroundAlongPath(Wave->PathFlown());
}

void UCataclysmMovementSkill::BeginAdvance(const FVector& Start)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World)
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
				   GetCurrentActivationInfo(), true, true);
		return;
	}

	StepsTaken = 0;
	WalkedCm = 0.0f;
	ExtendedCm = 0.0f;
	EnemiesHit = 0;
	StruckAlready.Reset();
	ArrivedAt = Start;
	WalkStart = Start;
	bDriftingBack = false;
	bRebounded = false;
	ReboundedAt = FVector::ZeroVector;
	ReboundedAlong = FVector::ZeroVector;
	TurnPoints.Reset();

	// HOLLOW STEP: a walked Charge passes through enemies until the ability ends, however it ends (`EndAbility`). It
	// already hits each enemy on its line once, so it gains no line hit. AND A ROW STATING `PassesThroughEnemies=1`
	// passes the same way: the Staff's Wraithwalk, "straight through anything in the way" (the Death skills merge).
	if (Params.bPassesThroughEnemies || PassesThroughEnemies())
	{
		PassingThroughFrom = Start;
		PassThroughEnemies(true);
	}

	// THE DIRECTION, TAKEN ONCE. `AimedPointWithin` is what every other movement
	// mode uses to find where the player pointed, and taking it here rather than
	// on each step is the whole of "cannot be turned aside" -- for a walk with no
	// `charge_turn_degrees`, which is every walk but one a row steers (below).
	//
	// FLATTENED, so an advance does not walk into the floor or the sky when the
	// cursor lands on ground above or below the caster.
	FVector Facing = AimedPointWithin(ScaledRangeCm()) - Start;
	Facing.Z = 0.0f;
	Advance = Facing.GetSafeNormal();

	if (Advance.IsNearlyZero())
	{
		// Nowhere to walk. With no player controller there is no cursor, so
		// `AimedPointWithin` falls back to the caster's own facing, which is why
		// this is rare rather than ordinary -- but a caster with no facing at all
		// would otherwise walk on the spot for three seconds.
		Advance = AimDirection();
		Advance.Z = 0.0f;
		Advance = Advance.GetSafeNormal();
	}

	// AND A ROW MAY SEND THE WALK IN A RANDOM DIRECTION, as it does a move that arrives at once. Ruled 2026-10-07.
	// Rolled once, here, and never again: the walk still cannot be turned aside.
	//
	// AND A ROW MAY LET THE WALK TURN TOWARD THE AIM: "Your Shield Charge turns to follow your aim as it runs, up to
	// 90 degrees in all" (WAR-SHD-M-6, issue #3119, ruled 2026-12-09). Asked once, here, with the skill's tags; the
	// turning is `TurnTowardTheAim`, on each step. A WALK SENT IN A ROLLED DIRECTION IS NEVER STEERED, a judgement
	// ruled the same day: the random direction's sentence says where the player pointed decides nothing.
	TurnDegreesLeft = FMath::Max(0.0f, WornRowStat(ChargeTurnDegreesStat));
	FVector RolledWay;
	if (RolledDirection(RolledWay))
	{
		Advance = RolledWay;
		TurnDegreesLeft = 0.0f;
	}

	// HOW FAR EACH STEP GOES. `Range` is how far the advance travels in total and
	// `Duration` is how long it takes, so the two together are its speed, and the
	// row states both. Inexorable's fourteen metres in one and a half seconds is
	// 9.3 metres a second, a little over twice a Ravager's 4.6 metre walk.
	SpeedCmPerSecond = ScaledRangeCm() / Params.Duration;
	LastSearchedFrom = Start;

	// "NOTHING CAN TOUCH YOU WHILE YOU DRIFT", FOR THE WHOLE WALK. Issue #2885, the Death draft's N18, slice DS5: the
	// Staff's Wraithwalk. The flicker's own call (`ActivateAbility`), for the walk's `Duration`, the time the stop timer
	// below ends it at: until 2026-11-24 only a flicker read `Untargetable=1`, and a walked charge stating it was
	// touchable throughout. A walk cut short keeps what is left of it, as a flicker cut short does: the tag runs out by
	// its own time and is not taken off at the end.
	if (Params.bUntargetable)
	{
		UCataclysmSkillEffects::ApplyUntargetable(Self, Self, Params.Duration);
	}

	// THE ENGINE MOVES THE CHARACTER, AND THIS SKILL USED TO DO IT ITSELF. Until
	// 2026-09-02 `AdvanceOneStep` teleported the character 46.7cm at a time with
	// `SetActorLocation`, ten times a second. The project owner played it and
	// reported "a jerky set of steps, and the character is just sliding". Both
	// halves of that follow from the same cause: the camera follows a position
	// that only changed ten times a second against sixty rendered frames, and the
	// walk animation is driven by the movement component's velocity, which a
	// teleport never writes. Issue #1169.
	//
	// A ROOT MOTION SOURCE IN `Override` MODE, WHICH IS WHAT "CANNOT BE TURNED
	// ASIDE" MEANS TO A MOVEMENT COMPONENT. It replaces the character's velocity
	// rather than adding to it, so the player's own input decides nothing while
	// it runs -- the same sentence the player controller's `PawnCannotWalk`
	// enforces on the input side, now true of the movement itself as well.
	//
	// THE STRENGTH IS A SPEED. `FRootMotionSource_ConstantForce` multiplies the
	// direction by it and the accumulate mode is Override, so the character
	// travels at exactly this many centimetres a second for exactly this long:
	// `Range` over `Duration`, and then `Range` again.
	//
	// IT STOPS DEAD AT THE END rather than sliding on, because the row's own
	// sentence is about being unable to stop until it is over.
	//
	// NOTHING HAPPENS FOR AN ACTOR WITH NO CHARACTER MOVEMENT COMPONENT, and the
	// engine's own task checks for one. That is every caster an automation test
	// builds, which is why the tests move their fighters by hand.
	if (UAbilityTask_ApplyRootMotionConstantForce* Push =
			UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
				this, FName(TEXT("CataclysmAdvance")), Advance,
				SpeedCmPerSecond, Params.Duration, /*bIsAdditive=*/false,
				/*StrengthOverTime=*/nullptr,
				ERootMotionFinishVelocityMode::SetVelocity,
				/*SetVelocityOnFinish=*/FVector::ZeroVector,
				/*ClampVelocityOnFinish=*/0.0f, /*bEnableGravity=*/false))
	{
		// REQUIRED FROM C++ AND NOT FROM A BLUEPRINT. `NewAbilityTask` builds the
		// task; nothing registers it or starts it ticking until this is called,
		// and the Blueprint node does it for you.
		Push->ReadyForActivation();
	}

	World->GetTimerManager().SetTimer(
		AdvanceTimer, this, &UCataclysmMovementSkill::AdvanceOneStep,
		SecondsPerAdvanceStep, /*bLoop=*/true,
		/*InFirstDelay=*/SecondsPerAdvanceStep);

	// IN A MEMBER, so `EndAbility` can clear it by name. See `StopTimer`.
	World->GetTimerManager().SetTimer(
		StopTimer, this, &UCataclysmMovementSkill::FinishAdvance,
		Params.Duration, /*bLoop=*/false);

	// AND HOW IT RUNS, for as long as it does, however it ends (`BeABodyAgain` in `EndAbility`): what goes along with the user, and its body.
	FCataclysmSkillVisuals::EndLasting(FlightEffects);
	FlightEffects = FCataclysmSkillVisuals::BeginLasting(Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Carried,
														 HowFullItsBlowIs());
	HoldItsMovement();
}

const TCHAR* UCataclysmMovementSkill::BlinkLeavesADecoySecondsStat = TEXT("blink_leaves_a_decoy_seconds");

float UCataclysmMovementSkill::DecoySecondsWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Foul Wake's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(BlinkLeavesADecoySecondsStat), SkillTags, 0.0f)) : 0.0f;
}

ACataclysmMinion* UCataclysmMovementSkill::LeaveTheDecoyAt(const FVector& Where, float Seconds)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || Seconds <= 0.0f)
	{
		return nullptr;
	}
	ACataclysmMinion* Decoy =
		ACataclysmMinion::LeaveFoulWakeDecoy(Self, Where, Seconds, DecoyTauntRadiusCm, DecoyTauntEverySeconds);
	if (!Decoy)
	{
		return nullptr;
	}

	// ITS BURST IS TIMED ON THE DECOY, NOT ON THIS SKILL: the engine clears a skill's own timers when its use ends,
	// which a blink's does at once. A decoy gone before then takes its timer with it.
	const TWeakObjectPtr<UCataclysmMovementSkill> Skill(this);
	const TWeakObjectPtr<ACataclysmMinion> Weak(Decoy);
	FTimerHandle Unused;
	World->GetTimerManager().SetTimer(
		Unused, FTimerDelegate::CreateWeakLambda(Decoy, [Skill, Weak]()
		{
			if (UCataclysmMovementSkill* Bursting = Skill.Get())
			{
				Bursting->BurstTheDecoy(Weak.Get());
			}
		}),
		Seconds, /*bLoop=*/false);

	// AND A DECOY KILLED BEFORE ITS SECONDS BURSTS AS IT DIES (ruled 2026-12-19), heard once per skill.
	if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World); Events && !Events->OnDeath.IsBoundToObject(this))
	{
		DecoyDeathHandle = Events->OnDeath.AddUObject(this, &UCataclysmMovementSkill::OnSomeoneDiedNearADecoy);
	}
	ShowTheDecoy(*Decoy);
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' left a decoy at (%.0f, %.0f) for %.1f seconds."), *SkillName, Where.X,
		   Where.Y, Seconds);
	return Decoy;
}

void UCataclysmMovementSkill::ShowTheDecoy(ACataclysmMinion& Decoy) const
{
	const ACharacter* const Player = Cast<ACharacter>(Avatar());
	if (!Player || !FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Stands))
	{
		return;
	}
	const FName Type = TypeItsEffectsAreDrawnAs();
	TInlineComponentArray<UMeshComponent*> ItsOwn(&Decoy);
	// IT STANDS ON THE SAME FLOOR AS THE USER DID, whatever the height of a minion's own body.
	const float PlayersHalfCm = Player->GetSimpleCollisionHalfHeight();
	const FVector Higher(0.0, 0.0, PlayersHalfCm - Decoy.GetSimpleCollisionHalfHeight());
	if (UPoseableMeshComponent* const Figure = FCataclysmSkillBodies::StandIn(Decoy, *Player, Type))
	{
		Figure->AddWorldOffset(Higher);
		for (UMeshComponent* const Part : ItsOwn)
		{
			Part->SetHiddenInGame(true);
		}
	}
	FCataclysmSkillVisuals::BeginLasting(&Decoy, LooksAs(), Type, ECataclysmVisualMoment::Stands, Decoy.GetRootComponent(), NAME_None, Higher, PlayersHalfCm);
}

void UCataclysmMovementSkill::BurstTheDecoy(ACataclysmMinion* Decoy)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!IsValid(Decoy) || !Decoy->bIsFoulWakeDecoy || Decoy->bFoulWakeDecoyHasBurst || !Self || !World)
	{
		return;
	}
	Decoy->bFoulWakeDecoyHasBurst = true;

	// THE SKILL'S OWN RADIUS, 3.5 M TIMES AREA OF EFFECT (ruled), round where the decoy stands, for the sentence's 80%,
	// with the skill's burn chance, which `HitTargets` carries.
	const FVector Where = GatherBeforeTheStrike(Decoy->GetActorLocation());
	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(World, Self, Where, ScaledRadiusCm());
	{
		FCataclysmAreaStrike RoundTheDecoy(*this, AreaFor(Where, ScaledRadiusCm()), DecoyBurstPercent);
		HitTargets(Caught, DecoyBurstPercent);
		DrawOnWhomItLanded(Caught, Where);
	}
	++DecoysBurst;
	DecoyBurstBlows += Caught.Num();
	if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Rupture))
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Rupture, Where, Where);
	}
	else
	{
		UCataclysmStrikeEffect::PlayAt(Self, Where, FVector::ForwardVector,
									   UCataclysmStrikeEffect::DamageTypeFor(Self, ElementTag()), ScaledRadiusCm());
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s''s decoy burst, striking %d."), *SkillName, Caught.Num());

	// AND IT GOES, giving back its reserve. A decoy killed is already going by its death.
	if (!UCataclysmSkillEffects::IsDead(Decoy) && !Decoy->IsActorBeingDestroyed())
	{
		Decoy->Destroy();
	}
}

const TCHAR* UCataclysmMovementSkill::MovementReadyAgainDraggingStat = TEXT("movement_ready_again_dragging");
const TCHAR* UCataclysmMovementSkill::MovementReadyAgainTimesStat = TEXT("movement_ready_again_times");

void UCataclysmMovementSkill::ReadyAgainFor(int32 Dragged)
{
	const int32 Needed = FMath::RoundToInt(FromWornRows(MovementReadyAgainDraggingStat));
	if (Needed <= 0 || bFreeRepeat)
	{
		return;
	}
	// "IN A ROW" IS OVER ONCE THE COOLDOWN IT GAVE BACK WOULD HAVE RUN OUT, ruled by the coordinating session 2026-12-23: a use
	// after that is one it would have been ready for anyway.
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (ReadyAgainInARow > 0
		&& Now - ReadyAgainAtSeconds
			> CooldownAfterReduction(GetAbilitySystemComponentFromActorInfo(), GetBaseCooldown(), SkillTagsForStats()))
	{
		ReadyAgainInARow = 0;
	}
	if (Dragged < Needed || ReadyAgainInARow >= FMath::RoundToInt(FromWornRows(MovementReadyAgainTimesStat)))
	{
		ReadyAgainInARow = 0;
		return;
	}
	++ReadyAgainInARow;
	ReadyAgainAtSeconds = Now;
	// ITS OWN COOLDOWN, AS A ROW STATING `RefundsCooldown=Self` GIVES IT BACK.
	TGuardValue<FString> Named(Params.RefundsCooldown, TEXT("Self"));
	RefundCooldown();
}

void UCataclysmMovementSkill::OnSomeoneDiedNearADecoy(const FCataclysmDeathNotice& Notice)
{
	ACataclysmMinion* Decoy = Cast<ACataclysmMinion>(Notice.Victim);
	if (Decoy && Decoy->bIsFoulWakeDecoy && !Decoy->bFoulWakeDecoyHasBurst && Decoy->Summoner.Get() == Avatar())
	{
		BurstTheDecoy(Decoy);
	}
}

void UCataclysmMovementSkill::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
											const FGameplayAbilityActorInfo* ActorInfo,
											const FGameplayAbilityActivationInfo ActivationInfo) const
{
	// A CIRCLING FLICKER'S COOLDOWN STARTS WHEN IT ENDS, however it ends: put off here, at the commit, and started by
	// `EndAbility`, as a held rack's is. The owner, 2026-12-21: "Today it starts when you press the key, so with enough
	// cooldown reduction one Danse Macabre can follow another and nothing can ever hit you." NOT A FLICKER A ROW CHAINS
	// FROM ENEMY TO ENEMY (Veilstep's), which runs for its few steps and protects nobody.
	// AND SO DOES A STAY INSIDE AN ENEMY'S (Under Its Skin): "20 s from the moment you come out".
	const bool bCircles = Params.MovementMode == ECataclysmMovementMode::Flicker && Params.Duration > 0.0f
		&& Params.Interval > 0.0f && !ChainsFromEnemyToEnemy();
	if (!bStartingTheCooldownAtTheEnd && !bFreeRepeat
		&& (bCircles || Params.MovementMode == ECataclysmMovementMode::Inside))
	{
		bCooldownWaitsForTheEnd = true;
		return;
	}
	Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo);
}

void UCataclysmMovementSkill::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// A MOVE CUT SHORT STOPS WHERE IT IS, BY NAME. Ruled 2026-10-08.
	// `AdvanceTimer` strikes what a walk has passed through, ten times a
	// second; `FlickerTimer` makes a flicker's next arrival; `StopTimer` ends
	// either at its `Duration`, and for a walk that end is `FinishAdvance`: the
	// ground along the walk, a row's zones, its explosions and its pull. A move
	// a hit interrupts does none of them.
	//
	// THE ENGINE CLEARS THEM AS WELL, as `UCataclysmStrikeSkill::EndAbility`
	// says of its own, and this does not lean on that. An ordinary end is
	// `FinishAdvance` or `FinishFlicker`, called by `StopTimer` itself after it
	// has cleared the repeating one, so there is nothing left for these to stop.
	//
	// THE WALK ITSELF IS STOPPED BY THE ENGINE AND NOT HERE.
	// `UGameplayAbility::EndAbility` tells every task of the ability that its
	// owner has ended, and `UAbilityTask_ApplyRootMotionConstantForce::OnDestroy`
	// then removes its root motion source from the movement component. The
	// source was made with `ERootMotionFinishVelocityMode::SetVelocity` and a
	// velocity of nought, which the movement component applies when it removes
	// a source, so the character is left standing where the push had carried it
	// rather than sliding on.
	//
	// EVERY OTHER MODE ARRIVES IN THE CALL THAT USED IT and is never found
	// running between two calls, so there is nothing of theirs to stop.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AdvanceTimer);
		World->GetTimerManager().ClearTimer(FlickerTimer);
		World->GetTimerManager().ClearTimer(StopTimer);
		// AND A LEAP'S RETURN WINDOW, ON EVERY WAY OUT. See `MovementReturnsWithinSecondsStat`.
		World->GetTimerManager().ClearTimer(ReturnWindowTimer);
		// AND A HELD CHAIN'S NEXT RUSH. See `MovementRushesWhileHeldStat`.
		World->GetTimerManager().ClearTimer(RushTimer);
	}
	bMayReturn = false;
	FCataclysmSkillVisuals::EndLasting(MarkOfTheReturn);
	bKeyReleasedSinceTheLeap = false;
	bRushKeyHeld = false;
	// AND A FLIGHT CUT SHORT IS OVER WHERE IT IS: its timers are cleared above, its force by the engine as a walk's is, and
	// its pass through bodies below. It does not land. See `MovementBlinkFliesSecondsStat`.
	bFlying = false;
	BeABodyAgain();
	// AND A LEAP CUT SHORT stands where it was going to land, and strikes nothing there. See `LeapSeconds`.
	if (bInTheAir)
	{
		bInTheAir = false;
		bPressedAgainInTheAir = false;
		// WHAT WAITED FOR ITS BLOW GOES WITH IT, as with every blow that is given up.
		if (UCataclysmAbilitySystemComponent* const Mine =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			Mine->DropWhatFollowsTheUse();
		}
		if (ACataclysmPlayerCharacter* const Leaper = Cast<ACataclysmPlayerCharacter>(Avatar()))
		{
			Leaper->LandTheBody();
			Leaper->StopTheMovement(UCataclysmAbilitySystemComponent::CancelledSwingBlendOutSeconds);
			if (WeaponGlow)
			{
				FCataclysmSkillBodies::CoolWeapon(*Leaper, WeaponGlow);
			}
		}
	}

	// HOLLOW STEP'S MASK IS RESTORED ON EVERY WAY OUT, a cancelled or interrupted walked Charge included, and the mover
	// is put outside any enemy it stopped inside (the Death trees' slice C6e, as ruled, H1 condition 3).
	if (bPassingThrough)
	{
		PassThroughEnemies(false);
		StepOutOfEnemies(PassingThroughFrom);
	}

	// A SINK CUT SHORT, by a death or anything else that ends the skill, brings the character back into sight and
	// touchable. An ordinary sink ends at its burst, which has done both already.
	if (bSunk)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(SinkTimer);
		}
		bSunk = false;
		RiseFromTheSink();
	}
	bBurstingFromTheSink = false;

	// AND SO DO A HANG OVER THE POINT AND A STAY UNDER THE FLOOR CUT SHORT (2026-12-23): no landing, and everybody is back.
	StopHanging();
	BringEverybodyUp();

	// AND A STAY INSIDE AN ENEMY CUT SHORT COMES OUT WITHOUT A BLOW. Its cooldown starts below, as a flicker's does.
	LeaveTheHost();
	HostOfTheStay.Reset();

	// AND ONE A LETHAL HIT USED DOES NOT LEAVE THE CHARACTER IN A CHASM OR OUTSIDE A 1 ON 1 ARENA.
	if (UsedForALethalHitFrom.IsSet())
	{
		UCataclysmMovement::BringBackFromWhereItMayNotEnd(Avatar(), UsedForALethalHitFrom.GetValue());
		UsedForALethalHitFrom.Reset();
	}

	// A USE THAT WAS PAID FOR HAS ENDED, which Arrival's clock counts from (the Death trees' slice C6b2, 2026-11-25).
	// A move cut short counts as well: it has ended. ONLY FOR A SKILL MADE FOR THE MOVEMENT SLOT, the slot the use's
	// clock (`NoteMovementSkillUsed`) and Glancing Cuts' record ask. Cleared first, so the event the note raises
	// cannot see it again.
	const bool bAPaidMovementSkillUse = bPaidForThisUse && GetDesignedSlot() == ECataclysmAbilitySlot::Movement;
	bPaidForThisUse = false;
	if (bAPaidMovementSkillUse)
	{
		if (UCataclysmAbilitySystemComponent* Mover =
				Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			Mover->NoteMovementSkillEnded();
		}
	}

	// AND A FLICKER'S COOLDOWN, OR THAT OF A STAY INSIDE AN ENEMY, STARTS NOW, at its end, however it ended. Before the base ends the use, while its actor
	// info is still its own. NOT WHEN REAP AGAIN PAID FOR IT: that spend clears the cooldown the use started, and this one
	// had not started when it was made.
	if (bCooldownWaitsForTheEnd)
	{
		bCooldownWaitsForTheEnd = false;
		if (ReapAgainSpentThisUse <= 0.0f)
		{
			bStartingTheCooldownAtTheEnd = true;
			ApplyCooldown(Handle, ActorInfo, ActivationInfo);
			bStartingTheCooldownAtTheEnd = false;
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility,
					  bWasCancelled);
}

void UCataclysmMovementSkill::KnockAsideAlong(const FVector& From, const FVector& To)
{
	if (Params.MovementMode != ECataclysmMovementMode::Charge || Params.KnockbackCm <= 0.0f || bKnockAsideOffForTest)
	{
		return;
	}
	bKnocksAsideFromALine = true;
	bKnockAsideClearsTheLane = true;
	KnockAsideLineFrom = From;
	KnockAsideLineTo = To;
}

void UCataclysmMovementSkill::StopKnockingAside()
{
	// NOT WHILE A WAVE FLIES: its own line stays until it finishes (`WaveFinished`). A charge sent as a wave walks
	// nothing, so the two never overlap; this only keeps the rule from depending on that.
	if (!bKnockAsideClearsTheLane)
	{
		return;
	}
	bKnocksAsideFromALine = false;
	bKnockAsideClearsTheLane = false;
}

float UCataclysmMovementSkill::HowFullItsBlowIs() const
{
	// HALF AT THE ROW'S OWN WAY, so that one an enchantment makes twice as long goes on growing.
	return Params.RangeCm > 0.0f && UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Meter"))
		? FMath::Clamp(WalkedCm / (2.0f * Params.RangeCm), 0.0f, 1.0f)
		: Super::HowFullItsBlowIs();
}

void UCataclysmMovementSkill::AdvanceOneStep()
{
	AActor* Self = Avatar();
	if (!Self || SpeedCmPerSecond <= 0.0f)
	{
		return;
	}

	// WHERE THE CHARACTER WAS WHEN THIS LAST RAN, AND WHERE IT IS NOW. The
	// movement component has been moving it every frame in between; this asks how
	// far it got rather than deciding it. See the header.
	//
	// THE DISTANCE IS THE GROUND ACTUALLY COVERED, which is what keeps it honest:
	// a charge held against a wall covers none, so it adds nothing to the tally
	// and grows no stronger. That was true before and it is true for a better
	// reason now, because the movement component is what stopped against the
	// wall.
	const FVector Before = LastSearchedFrom;
	const FVector After = Self->GetActorLocation();
	LastSearchedFrom = After;

	WalkedCm += static_cast<float>(FVector::Dist2D(Before, After));
	ArrivedAt = After;
	++StepsTaken;
	if (UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("Meter")))
	{
		FCataclysmSkillVisuals::SetStrength(FlightEffects, HowFullItsBlowIs());
	}

	// A STEERED WALK TURNS TOWARD THE AIM BEFORE THE SEARCH, so the direction the movement component carries the
	// character on from here is the turned one. The search below covers the ground already walked, Before to After,
	// whichever way it went.
	TurnTowardTheAim(After);

	// AND A WALK THAT HAS HIT A WALL REBOUNDS OFF IT, WHEN A ROW SAYS SO, once a use (Bull Rush's skill enchantment,
	// WAR-FST-M-3, 2026-12-18): world geometry just ahead, straight along the way it runs. BEFORE THE SEARCH, which
	// still covers the ground this step walked; `StruckAlready` is kept. See `ChargeReboundsMetresStat`.
	if (!bRebounded && !bDriftingBack && ReboundsCm() > 0.0f)
	{
		const ACharacter* Walker = Cast<ACharacter>(Self);
		const float EdgeCm = Walker && Walker->GetCapsuleComponent()
			? Walker->GetCapsuleComponent()->GetScaledCapsuleRadius()
			: 50.0f;
		FCollisionQueryParams Ignoring(SCENE_QUERY_STAT(CataclysmChargeRebound), /*bTraceComplex=*/false, Self);
		FHitResult Wall;
		if (GetWorld()->LineTraceSingleByObjectType(Wall, After, After + Advance * (EdgeCm + ReboundWallWithinCm),
													FCollisionObjectQueryParams(ECC_WorldStatic), Ignoring))
		{
			BeginRebound(After, Wall.ImpactNormal);
		}
	}

	// "THROWING ASIDE AND SETTING ALIGHT EVERYTHING YOU PASS THROUGH." The line
	// from where the last search ended to where the character is now, at the
	// skill's own radius, so nothing between two searches is missed however far
	// the character travelled in between.
	TArray<AActor*> Caught;
	for (AActor* One : UCataclysmTargeting::FindEnemiesInLine(
			GetWorld(), Self, Before, After, ScaledRadiusCm()))
	{
		// NOTHING IS STRUCK TWICE, WHICH IS THE ONE THING A CHARGE NEEDS AND AN
		// ARRIVAL DOES NOT. A creature standing beside the path would otherwise
		// be hit on every one of a charge's searches.
		if (StruckAlready.Contains(One))
		{
			continue;
		}

		StruckAlready.Add(One);
		Caught.Add(One);
	}

	if (Caught.IsEmpty())
	{
		return;
	}

	EnemiesHit += Caught.Num();

	// AND THE BLOW GROWS WITH THE DISTANCE ALREADY WALKED. "The further you
	// walked, the harder it hits", written as `MoreDamagePer=3;
	// ScalingSource=Meter`. `HitScaled` reads the skill's own damage percent, so
	// the multiplier is applied to that rather than to the character.
	//
	// AND THE BLOW IS TOLD THE WALK SO FAR, which is `WalkedCm` with this
	// step's ground already added above. Ruled 2026-10-08: not the whole walk,
	// and no blow is held back until the walk ends. An enemy met early is
	// struck with a small share of the range behind the blow and one met at
	// the end with nearly all of it.
	// ASIDE FROM THE LINE THE CHARGE IS RUNNING NOW, the owner's ruling of 2026-12-13 (`KnockAsideAlong`): through where
	// it is, along the way it went this step, or the way it faces when it covered no ground. A steered charge turns, so
	// a line fixed where it began would push square to a path it has left. Long enough either way that the nearest point
	// to any enemy this step caught lies inside it.
	{
		FVector Heading = (After - Before).GetSafeNormal2D();
		if (Heading.IsNearlyZero())
		{
			Heading = Self->GetActorForwardVector().GetSafeNormal2D();
		}
		const float Reach = ScaledRangeCm() + ScaledRadiusCm();
		KnockAsideAlong(After - Heading * Reach, After + Heading * Reach);
	}
	HitScaledAsACharge(Caught, TArray<AActor*>(), WalkedCm);
	StopKnockingAside();
	DrawOnWhomItLanded(Caught, After);

	// AND THE ROW'S NAMED EFFECTS ON WHAT THIS STEP'S BLOW LANDED ON, once each, since `Caught` holds only what no
	// earlier step struck. Issue #2885, N22: the Spear's Pale Rider Cripples "everything in your path".
	LayTheRowsEffectsOn(Caught);

	// AND THE HIT A ROW GIVES EVERYTHING ON THE PATH, once each: `Caught` holds only what no earlier step struck.
	// Ruled 2026-10-07.
	HitWhatThePathCrossed(Caught);

	// AND EACH OF THEM THE CHARGE KILLED CARRIES IT FURTHER, WHEN A ROW SAYS SO. Last, so every blow of this step counts.
	LengthenTheWalkForKills(Caught);
}

void UCataclysmMovementSkill::TurnTowardTheAim(const FVector& From)
{
	if (TurnDegreesLeft <= 0.0f)
	{
		return;
	}

	// THE AIM ALONG THE GROUND, read now: `AimPoint` asks the player controller for the point under the cursor each
	// time it is called, so the walk follows the cursor as it moves. With no aim away from where the character stands
	// there is nothing to turn toward.
	FVector ToAim = AimPoint() - From;
	ToAim.Z = 0.0f;
	ToAim = ToAim.GetSafeNormal();
	if (ToAim.IsNearlyZero())
	{
		return;
	}

	// THE SIGNED ANGLE FROM THE HEADING TO THE AIM, positive toward +Y (to the left, seen from above with +X ahead).
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(
		static_cast<float>(Advance.X * ToAim.Y - Advance.Y * ToAim.X),
		static_cast<float>(Advance.X * ToAim.X + Advance.Y * ToAim.Y)));
	const float Limit = FMath::Min(ChargeTurnDegreesPerStep, TurnDegreesLeft);
	const float Turn = FMath::Clamp(Yaw, -Limit, Limit);
	if (FMath::IsNearlyZero(Turn, 0.01f))
	{
		return;
	}

	Advance = Advance.RotateAngleAxis(Turn, FVector::UpVector).GetSafeNormal2D();
	TurnDegreesLeft = FMath::Max(0.0f, TurnDegreesLeft - FMath::Abs(Turn));
	TurnPoints.Add(From);

	// AND THE CHARACTER IS CARRIED THE NEW WAY. The movement component moves it by the constant force `BeginAdvance`
	// started, named "CataclysmAdvance", whose `Force` is the direction times the speed; changing it changes the
	// velocity the source gives from the next movement tick. A caster with no character movement component (every
	// fighter a test builds by hand) has no force to change, and the controller's input direction
	// (`AdvanceDirectionFor`) reads `Advance` itself.
	bool bForceTurned = false;
	if (const ACharacter* Walker = Cast<ACharacter>(Avatar()))
	{
		if (UCharacterMovementComponent* Moves = Walker->GetCharacterMovement())
		{
			const TSharedPtr<FRootMotionSource> Source = Moves->GetRootMotionSource(FName(TEXT("CataclysmAdvance")));
			if (Source.IsValid() && Source->GetScriptStruct() == FRootMotionSource_ConstantForce::StaticStruct())
			{
				static_cast<FRootMotionSource_ConstantForce*>(Source.Get())->Force = Advance * SpeedCmPerSecond;
				bForceTurned = true;
			}
		}
	}

	// ONE LINE A TURN, so a press in play shows the turn reached the force.
	UE_LOG(LogCataclysm, Log,
		TEXT("'%s' turned %.1f degrees toward the aim, %.1f left; heading (%.2f, %.2f); the movement force %s."),
		*SkillName, Turn, TurnDegreesLeft, Advance.X, Advance.Y,
		bForceTurned ? TEXT("turned with it") : TEXT("was not found, so only the direction turned"));
}

void UCataclysmMovementSkill::FinishAdvance()
{
	// THE STEP TIMER IS STOPPED BEFORE THE ABILITY ENDS, not left to
	// `EndAbility`. A looping timer on an object the engine keeps alive would go
	// on walking the character after the skill was over, for ever, because
	// nothing else clears it.
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AdvanceTimer);
	}

	// THE WAY BACK OF A DRIFT LEAVES NOTHING AT ITS END (Wraithwalk's skill enchantment, DTH-STF-M-5, 2026-12-14): what
	// the walk leaves was left when the outward walk ended. See `MovementDriftsBackStat`.
	if (bDriftingBack)
	{
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' drifted back; it struck %d in all."), *SkillName, EnemiesHit);
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
				   GetCurrentActivationInfo(), true, false);
		return;
	}

	DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, ArrivedAt, ArrivedAt, Avatar());

	// THE GROUND IS LEFT ALONG THE WHOLE WALK RATHER THAN AT EITHER END, which is
	// what a charge already does and what "leave a trail of fire behind you"
	// means for the rows that state one. Inexorable states none, so this is idle
	// for it and correct for whatever states one next.
	//
	// WHERE THE WALK BEGAN IS `WalkStart`, RECORDED AS IT BEGAN, and a walk that turned leaves its ground piece by
	// piece along the corners it turned at (`TurnPoints`), not on one line cut across the curve. Until 2026-12-09 the
	// start was worked out here as the arrival less the direction times the distance walked, which is only true of a
	// straight walk; it became wrong the day a walk could turn (WAR-SHD-M-6, issue #3119).
	TArray<FVector> Walked = {WalkStart};
	Walked.Append(TurnPoints);
	Walked.Add(ArrivedAt);
	LeaveGroundAlongPath(Walked);

	// AND A ROW'S ZONES, WHERE THE WALK BEGAN AND WHERE IT ENDED, as the arrival of an instant move leaves them.
	// Ruled 2026-10-06.
	LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, WalkStart);
	LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, ArrivedAt);
	LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, ArrivedAt);

	// AND A ROW'S EXPLOSIONS AND ITS PULL, where the walk began and where it ended, as an instant move makes them.
	// Ruled 2026-10-07.
	ExplodeAtBothEnds(WalkStart, ArrivedAt);
	PullNearbyToWhereItArrived();

	// AND EVERYTHING ON THE WAY IS STRUCK ONCE MORE, for a use made twice: Pale Rider (2026-12-23). AS A DEVICE CASTS THE
	// CHARGE, one blow on the whole line and nobody moved, at the skill's own figure and as long as the way it went.
	if (const float WayCm = static_cast<float>(FVector::Dist2D(WalkStart, ArrivedAt)); MadeTwiceShare > 0.0f && WayCm > 1.0f)
	{
		FCataclysmWeaponSkill Again = ACataclysmMinion::AsADeviceCasts(RowForItsTrap());
		Again.DamagePercent = DamagePercentOverride;
		Again.Params.StrikeLineCm = WayCm;
		FCataclysmUseFigures Figures = FiguresOfThisUse();
		Figures.MoreMultiplier *= MadeTwiceShare;
		StrikeOnceMoreLater(Again, Figures, WalkStart, ArrivedAt, SecondsToASecondBlow);
	}

	// AND THEN BACK TO WHERE IT BEGAN, WHEN A ROW SAYS SO. See `MovementDriftsBackStat`.
	if (DriftsBack() && BeginDriftBack())
	{
		return;
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' advanced %.0fcm over %d steps and struck %d."),
		*SkillName, WalkedCm, StepsTaken, EnemiesHit);

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

const TCHAR* UCataclysmMovementSkill::SwapGroundFollowsPartnerStat = TEXT("swap_ground_follows_partner");

bool UCataclysmMovementSkill::SwapGroundFollowsPartner() const
{
	return Params.MovementMode == ECataclysmMovementMode::Swap && WornRowStat(SwapGroundFollowsPartnerStat) > 0.0f;
}

const TCHAR* UCataclysmMovementSkill::ChargeExtendsPerKillMetresStat = TEXT("charge_extends_per_kill_metres");

float UCataclysmMovementSkill::ExtendsPerKillCm() const
{
	// A WALKED CHARGE ONLY, as the rebound is: an instant charge has no walk left to lengthen.
	if (Params.MovementMode != ECataclysmMovementMode::Charge || Params.Duration <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, WornRowStat(ChargeExtendsPerKillMetresStat)) * 100.0f;
}

void UCataclysmMovementSkill::LengthenTheWalkForKills(const TArray<AActor*>& Struck)
{
	const float PerKillCm = ExtendsPerKillCm();
	UWorld* World = GetWorld();
	if (PerKillCm <= 0.0f || !World || !IsActive() || SpeedCmPerSecond <= 0.0f || bDriftingBack || bRebounded)
	{
		return;
	}

	int32 Killed = 0;
	for (const AActor* One : Struck)
	{
		Killed += IsValid(One) && (UCataclysmSkillEffects::IsDead(One) || AtNoHealth(One)) ? 1 : 0;
	}

	// "UP TO 28 METERS" IS THE WHOLE CHARGE, its own range and what earlier kills added included.
	const float AddsCm = FMath::Min(PerKillCm * Killed, MostExtendedChargeCm - ScaledRangeCm() - ExtendedCm);
	if (AddsCm <= 0.0f)
	{
		return;
	}
	ExtendedCm += AddsCm;

	// WHAT THE WALK HAD LEFT, AND THE NEW METRES AT ITS OWN SPEED. A walk whose stop is due this very frame has nothing left.
	const float Left = FMath::Max(0.0f, World->GetTimerManager().GetTimerRemaining(StopTimer));
	const float Seconds = Left + AddsCm / SpeedCmPerSecond;
	if (Params.bUntargetable)
	{
		UCataclysmSkillEffects::ApplyUntargetable(Avatar(), Avatar(), Seconds);
	}
	CarryTheWalkOnFor(Seconds);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' killed %d and runs %.0fcm further, %.0fcm in all; %.2fs left."), *SkillName,
		   Killed, AddsCm, ScaledRangeCm() + ExtendedCm, Seconds);
}

void UCataclysmMovementSkill::CarryTheWalkOnFor(float Seconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// THE FORCE RUNNING NOW IS TAKEN OFF FIRST: it ends on its own timing, which may be after this frame, and two forces
	// of one name would both push.
	if (const ACharacter* Walker = Cast<ACharacter>(Avatar()))
	{
		if (UCharacterMovementComponent* Moves = Walker->GetCharacterMovement())
		{
			Moves->RemoveRootMotionSource(FName(TEXT("CataclysmAdvance")));
		}
	}
	if (UAbilityTask_ApplyRootMotionConstantForce* Push =
			UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
				this, FName(TEXT("CataclysmAdvance")), Advance,
				SpeedCmPerSecond, Seconds, /*bIsAdditive=*/false,
				/*StrengthOverTime=*/nullptr,
				ERootMotionFinishVelocityMode::SetVelocity,
				/*SetVelocityOnFinish=*/FVector::ZeroVector,
				/*ClampVelocityOnFinish=*/0.0f, /*bEnableGravity=*/false))
	{
		Push->ReadyForActivation();
	}

	// AND THE WALK ENDS WHEN IT HAS RUN; the steps run on.
	World->GetTimerManager().SetTimer(
		StopTimer, this, &UCataclysmMovementSkill::FinishAdvance,
		Seconds, /*bLoop=*/false);
}

const TCHAR* UCataclysmMovementSkill::ChargeReboundsMetresStat = TEXT("charge_rebounds_metres");

float UCataclysmMovementSkill::ReboundsCm() const
{
	// A WALKED CHARGE ONLY, as the drift back is: an instant charge has no walk to turn.
	if (Params.MovementMode != ECataclysmMovementMode::Charge || Params.Duration <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, WornRowStat(ChargeReboundsMetresStat)) * 100.0f;
}

bool UCataclysmMovementSkill::BeginRebound(const FVector& Here, const FVector& WallNormal)
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	const float ReboundCm = ReboundsCm();
	if (!Self || !World || SpeedCmPerSecond <= 0.0f || ReboundCm <= 0.0f || bRebounded)
	{
		return false;
	}

	// THE WAY IT RAN, REFLECTED ABOUT THE WALL'S FACE, ALONG THE GROUND. Straight back for a wall met square on, or for a
	// face that is not upright enough to give a direction along the ground.
	FVector Face = WallNormal;
	Face.Z = 0.0f;
	Face = Face.GetSafeNormal();
	FVector Way = Face.IsNearlyZero() ? -Advance : Advance - 2.0f * FVector::DotProduct(Advance, Face) * Face;
	Way.Z = 0.0f;
	Way = Way.GetSafeNormal();
	if (Way.IsNearlyZero())
	{
		Way = -Advance;
	}

	bRebounded = true;
	ReboundedAt = Here;
	ReboundedAlong = Way;
	Advance = Way;
	TurnDegreesLeft = 0.0f;
	const float Seconds = ReboundCm / SpeedCmPerSecond;

	// THE CORNER, so the ground the walk leaves follows it round, as a steered walk's turns do.
	TurnPoints.Add(Here);

	// WHAT THE WALK HAS STRUCK STAYS STRUCK, so the way back strikes only what it meets fresh -- unless the skill can
	// shotgun (owner, 2026-12-05), when the way back is a second pass that may strike everything again.
	if (CanShotgun())
	{
		StruckAlready.Reset();
	}

	if (Params.bUntargetable)
	{
		UCataclysmSkillEffects::ApplyUntargetable(Self, Self, Seconds);
	}

	// THE PUSH REPLACED, as the drift back replaces it, by one along the new way for the rebound's time, and the walk
	// ends when that has run.
	CarryTheWalkOnFor(Seconds);

	UE_LOG(LogCataclysm, Log, TEXT("'%s' rebounded off a wall at %s along %s, %.0fcm over %.2fs."), *SkillName,
		   *Here.ToCompactString(), *Way.ToCompactString(), ReboundCm, Seconds);
	return true;
}

bool UCataclysmMovementSkill::BeginDriftBack()
{
	AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || SpeedCmPerSecond <= 0.0f)
	{
		return false;
	}

	const FVector Here = Self->GetActorLocation();
	FVector Way = WalkStart - Here;
	Way.Z = 0.0f;
	const float WayCm = static_cast<float>(Way.Size());
	if (WayCm < 1.0f)
	{
		return false;
	}

	// EACH ENEMY ONCE ON EACH PASS: what the way out struck may be struck again on the way back.
	bDriftingBack = true;
	Advance = Way / WayCm;
	TurnDegreesLeft = 0.0f;
	LastSearchedFrom = Here;
	StruckAlready.Reset();
	const float Seconds = WayCm / SpeedCmPerSecond;

	if (Params.bUntargetable)
	{
		UCataclysmSkillEffects::ApplyUntargetable(Self, Self, Seconds);
	}

	// THE WAY OUT'S FORCE REPLACED BY ONE ALONG THE WAY BACK, and the steps started again: `FinishAdvance` stopped them.
	CarryTheWalkOnFor(Seconds);
	World->GetTimerManager().SetTimer(
		AdvanceTimer, this, &UCataclysmMovementSkill::AdvanceOneStep,
		SecondsPerAdvanceStep, /*bLoop=*/true,
		/*InFirstDelay=*/SecondsPerAdvanceStep);

	UE_LOG(LogCataclysm, Log, TEXT("'%s' drifts back %.0fcm to where it began, over %.2fs."), *SkillName, WayCm,
		   Seconds);
	return true;
}

void UCataclysmMovementSkill::FinishFlicker()
{
	// THE REPEAT IS STOPPED BEFORE THE ABILITY ENDS, not left to `EndAbility`.
	// A looping timer on an object the engine keeps alive would go on arriving
	// after the skill was over, for ever, because nothing else clears it.
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FlickerTimer);
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' made %d arrivals among %d enemies."),
		*SkillName, Arrivals, FlickerCircuit.Num());

	if (const AActor* Self = Avatar())
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, Self->GetActorLocation(), Self->GetActorLocation(), Self);
		MakeItsOwnMovement(ECataclysmMovementPart::End);
	}

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

// ==========================================================================
// Deployable -- Bolt Turret, Ballista, Iron Fortress
// ==========================================================================

float UCataclysmDeployableSkill::FervourReserveOfOne(const AActor* Self) const
{
	// THE MACHINE THE POP-UP NAMES, "Each gadget reserves N Fervour": one gadget of the set, and one of the set's first
	// kind where the set holds no gadget.
	const FCataclysmMinionSpawn* Named = Params.Minions.FindByPredicate(
		[](const FCataclysmMinionSpawn& Kind) { return Kind.Count > 0 && ACataclysmMinion::TypeIsAGadget(Kind.Type); });
	if (!Named)
	{
		Named = Params.Minions.FindByPredicate([](const FCataclysmMinionSpawn& Kind) { return Kind.Count > 0; });
	}
	return FervourReserveOfKind(Self ? Self : Avatar(), Named ? Named->Type : FString());
}

float UCataclysmDeployableSkill::FervourReserveOfKind(const AActor* Self, const FString& TypeName) const
{
	if (!Self)
	{
		return 0.0f;
	}
	// ASKED AS THE MACHINE IT PLACES: the skill's tags and the machine's own type row's, and `Type.Trap` only for a kind
	// that is a trap. The Saboteur tree edit, 2026-12-21. Until then this asked with the skill's tags alone, which name no
	// `Type.Gadget`, so Bag of Tricks, Efficient Design and "Your gadgets reserve 15%-30% reduced Fervour" lowered the
	// reserve of a gadget an enchantment makes and not a Bolt Turret's or a Ballista's. Those two rows and an enchantment's
	// are the whole of what names `Type.Gadget` here. IRON FORTRESS'S SKILL IS TAGGED `Type.Trap` because it places traps
	// too, so its ballistas took what lowers a trap's reserve; each machine is asked as what it is now (a judgement).
	FGameplayTagContainer Asked = SkillTags;
	Asked.RemoveTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false));
	Asked.AppendTags(ACataclysmMinion::TagsOfType(TypeName));

	// A TRAP TAKES THE ROW'S TRAP FIGURE WHEN IT STATES ONE. The Saboteur rework's slice (a), approved 2026-12-02:
	// Iron Fortress's ballistas stand until destroyed and reserve 20 each, its spike traps keep a trap's life and
	// reserve 5 each. Levelled and reduced as the gadget figure is, through the same helper.
	if (Params.TrapFervourReserve > 0.0f && !ACataclysmMinion::TypeIsAGadget(TypeName))
	{
		FCataclysmSkillShapeParams ForATrap = Params;
		ForATrap.FervourReserve = Params.TrapFervourReserve;
		return FervourReserveFor(Self, ForATrap, Asked, this);
	}
	return FervourReserveFor(Self, Params, Asked, this);
}

float UCataclysmDeployableSkill::FervourReserveOfSet(const AActor* Self) const
{
	const int32 MostActive = FMath::FloorToInt(ACataclysmMinion::TrapsMostActiveFor(Self));
	int32 TrapsThatMayStand = MostActive > 0 ? MostActive : MAX_int32;
	float Whole = 0.0f;
	for (const FCataclysmMinionSpawn& Kind : Params.Minions)
	{
		int32 Count = FMath::Max(0, Kind.Count);
		if (!ACataclysmMinion::TypeIsAGadget(Kind.Type))
		{
			Count = FMath::Min(Count, TrapsThatMayStand);
			TrapsThatMayStand -= Count;
		}
		Whole += FervourReserveOfKind(Self, Kind.Type) * static_cast<float>(Count);
	}
	return Whole;
}

int32 UCataclysmDeployableSkill::TrapsInTheSet() const
{
	int32 Traps = 0;
	for (const FCataclysmMinionSpawn& Kind : Params.Minions)
	{
		Traps += ACataclysmMinion::TypeIsAGadget(Kind.Type) ? 0 : FMath::Max(0, Kind.Count);
	}
	return Traps;
}

bool UCataclysmDeployableSkill::MovesInsteadOfPlacing(const FGameplayAbilitySpecHandle Handle,
													   const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AActor* Self = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (!Self || !PlacesAGadget())
	{
		return false;
	}
	// A GADGET TO MOVE: with none standing, a use that cannot place is refused as any other (a judgement: there is
	// nothing for the move to do, and a free use that does nothing would only start the cooldown).
	const bool bAGadgetStands = ACataclysmMinion::DevicesOf(Self).ContainsByPredicate(
		[](const ACataclysmMinion* Each) { return Each->IsGadget(); });
	if (!bAGadgetStands)
	{
		return false;
	}
	// THE OLDEST TRAPS MAKE ROOM BEFORE THE GADGETS MOVE, for a set that holds a trap (`ACataclysmMinion::RoomForTraps`).
	if (!ACataclysmMinion::RoomForTraps(Self, FervourReserveOfSet(Self), TrapsInTheSet()).bFits)
	{
		return true;
	}
	// THE COST ASKED AS THE PRESS ASKS IT, by the parent's own check, never this class's override.
	return !UCataclysmSkillTemplate::CheckCost(Handle, ActorInfo, nullptr);
}

bool UCataclysmDeployableSkill::CheckCost(const FGameplayAbilitySpecHandle Handle,
										  const FGameplayAbilityActorInfo* ActorInfo,
										  FGameplayTagContainer* OptionalRelevantTags) const
{
	return MovesInsteadOfPlacing(Handle, ActorInfo) || Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}

bool UCataclysmDeployableSkill::PlacesAGadget() const
{
	return Params.Minions.ContainsByPredicate(
		[](const FCataclysmMinionSpawn& Kind) { return Kind.Count > 0 && ACataclysmMinion::TypeIsAGadget(Kind.Type); });
}

int32 UCataclysmDeployableSkill::LivingDeployedCount()
{
	// DESTROYED OR DEAD, as `LivingMinionCount` below has counted since issue
	// #1957. Found while making issue #1528 and fixed under the ruling of
	// 2026-09-30: this dropped only destroyed gadgets, so a dead one held its
	// place under the cap until its body was removed.
	Deployed.RemoveAll([](const TObjectPtr<ACataclysmMinion>& Machine)
	{
		return !IsValid(Machine) || UCataclysmSkillEffects::IsDead(Machine);
	});
	return Deployed.Num();
}

ACataclysmMinion* UCataclysmDeployableSkill::DeployOne(const FString& InTypeName)
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}

	// NO COUNT CAP: THE POOL IS THE LIMIT. Issue #1934, ruled 2026-11-25 under the owner's ruling of 2026-11-20 on
	// issue #2787 ("that's limiting on its own"): a War machine reserves its row's Fervour, so it loses the count cap
	// it kept while it reserved nothing. A machine that does not fit is refused, nothing is made and nothing is
	// destroyed, as Summon Imp's is. `ActivateAbility` asks for a whole set before placing any of it.
	//
	// A SPIKE TRAP IS A TRAP YOU PLACED (the owner's approval of the Saboteur's changes, 2026-12-21): the oldest traps make
	// room for it, and under Precision Placement it takes the one before it away, so Iron Fortress leaves its last.
	const bool bATrap = !ACataclysmMinion::TypeIsAGadget(InTypeName);
	const float Reserve = FervourReserveOfKind(Self, InTypeName);
	const ACataclysmMinion::FTrapRoom Room = ACataclysmMinion::RoomForTraps(Self, Reserve, bATrap ? 1 : 0);
	if (!Room.bFits)
	{
		bRefusedForRoom = true;
		UE_LOG(LogCataclysm, Log,
			TEXT("DEPLOY REFUSED: '%s' has no room in its pool for another machine reserving %.0f Fervour: %s."),
			*SkillName, Reserve, *UCataclysmSkillTemplate::ReservedFervourByKindText(Self));
		return nullptr;
	}
	Room.ClearTheWay();

	// A GADGET WITH NO DURATION STANDS UNTIL IT IS DESTROYED, the owner's ruling from the playtest, built by the
	// Saboteur rework's slice (a) (approved 2026-12-02): Bolt Turret, Ballista and Iron Fortress's ballistas state no
	// Duration, and the reserve they hold for as long as they stand is the only limit on them. A life span of nought
	// is the engine's "never expires", as the converted-slot gadget's (`ACataclysmMinion::PlaceSkillGadget`).
	//
	// A ROW THAT STATES A DURATION KEEPS IT, gadget or not: the Death Crossbow's Effigy lasts its 5 seconds (Q1 of the
	// same approval: a standing taunt for good was not what the owner's ruling meant). AND A TRAP WITH NONE LASTS
	// TWENTY SECONDS, as every trap does (`ACataclysmMinion::SkillTrapSeconds`); this said that twenty was what an
	// undesigned row got, before a gadget could stand.
	const float Lifetime = Params.Duration > 0.0f
		? Params.Duration
		: (bATrap ? ACataclysmMinion::SkillTrapSeconds : 0.0f);

	// A MACHINE THAT STANDS IS PLACED WITH A SECOND, TAKEN AWAY AT ONCE, as `ACataclysmMinion::PlaceSkillGadget` places
	// its gadget: `ACataclysmMinion::Spawn` refuses a life span of nought, and the engine's `SetLifeSpan(0)` is "never
	// expires". Until the Saboteur rework's window of 2026-12-03 this passed the nought to `Spawn`, which refused it, so
	// no Bolt Turret or Ballista was placed at all.
	const bool bStands = Lifetime <= 0.0f;
	ACataclysmMinion* Machine = ACataclysmMinion::Spawn(
		Self, DeployLocation, bStands ? 1.0f : Lifetime, Params.bBurns, InTypeName,
		Params.MinionHealthPercent);

	if (Machine)
	{
		if (bStands)
		{
			Machine->SetLifeSpan(0.0f);
		}
		// ONE THAT STANDS ON A RING IS NOT LEFT INSIDE A WALL OR A BODY: the nearest free place, which `FindTeleportSpot`
		// gives unchanged when the place is free. One with none near keeps its place.
		if (Params.RingRadiusCm > 0.0f)
		{
			FVector Free = DeployLocation;
			if (Machine->GetWorld()->FindTeleportSpot(Machine, Free, Machine->GetActorRotation())
				&& FVector::Dist2D(Free, DeployLocation) <= MostOffTheRingCm)
			{
				Machine->SetActorLocation(Free, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
		Deployed.Add(Machine);

		// THE ROW AND THE LEVEL FACTOR OF THE SKILL THAT PLACED IT, READ NOW, ONCE, as Summon Imp records them on an imp
		// (`UCataclysmSummonSkill::RecordTheSkillOn`): its blows credit this skill with experience, and on a creature are
		// multiplied by this skill's level at the placing. The owner's report from the playtest, "Bolt turret isn't gaining
		// experience", the Saboteur rework's slice (a), 2026-12-02: this recorded neither, so every machine's blow credited
		// nothing and kept factor 1. Every machine a Deployable skill places, Iron Fortress's spike traps included.
		Machine->SummoningSkillRow = UCataclysmSkillLevels::RowThatLevels(this);
		Machine->LevelFactorOnCreatures = static_cast<float>(UCataclysmSkillLevels::LevelFactorOf(this));
		if (ACataclysmMinion::RowPlacesItReady(Machine->SummoningSkillRow))
		{
			Machine->StandsReady();
		}
		// AND THIS SKILL'S ROW TAGS, which the stats naming one machine skill are asked with (Ballista's fan, 2026-12-10).
		// The row's, not the effective ones a worn tag row may have changed, because rows match row tags.
		Machine->SummoningSkillTags = bSkillTagsStamped ? StampedSkillTags : SkillTags;
		// AND ITS RANGE AND ITSELF, for the bolt a row may give the machine (Effigy's skill enchantment, DTH-XB-S-2,
		// 2026-12-18): how far it reaches, and the skill its bolts name. See
		// `ACataclysmMinion::DeployableShootsWeaponPercentStat`.
		Machine->PlacingSkillRangeCm = ScaledRangeCm();
		Machine->PlacedBySkill = this;

		// AND ITS BLOWS LAY THE ROW'S EFFECT, WHEN THE ROW STATES ONE, through the function a summon skill calls
		// (`TeachTheRowsEffectsTo`). The Bolt Turret's sentence, "dealing damage and applying bleed on each hit", and its
		// `Effect=Bleed`, which until the Saboteur rework's slice (a), 2026-12-02, reached nothing. The only Deployable
		// row stating an `Effect` then. Nothing a Deployable skill does itself reads the cell: it hits nobody. OR A PIN,
		// which Ballista's row states (2026-12-23).
		if (!Params.Effect.IsEmpty() || !Params.ForcedMovement.IsEmpty())
		{
			TeachTheRowsEffectsTo(Machine);
		}

		// "RESERVES 5 FERVOUR WHILE IT STANDS." Issue #1934, the owner's approval of 2026-11-25. Through `HoldReserve`,
		// as every maker's, so the reserve reaches `ReservedFervourOf`, what is spendable is cut to it at once, and
		// everything that reads the reserve sees a machine as it sees an imp.
		UCataclysmCommand::HoldReserve(Self, Machine, Reserve);

		// AND IT TAUNTS THE ENEMIES NEAR IT, WHEN THE ROW SAYS SO: every enemy within the row's `Radius` of it, each
		// `Interval`, or each second when the row states none. Issue #2885, the Death Crossbow draft's C3, written for
		// its Effigy; nothing a War row places states it.
		if (Params.bTaunts)
		{
			Machine->BeginTaunting(Params.RadiusCm, Params.Interval);
		}

		// AND IT WIDENS ITS PLACER'S SIPHON, WHEN THE ROW SAYS SO: the Effigy, "If you have the Siphon keystone, the effigy
		// siphons the enemies around it too" (the Crossbow draft's C4, the Death finish slice A, 2026-11-26). Marked here
		// whatever the placer holds; `FCataclysmSiphon::Step` reads it only for a placer with a Siphon.
		Machine->bWidensSummonersSiphon = Params.bSiphonsAround;

		// AND THE SABOTEUR'S FERVOUR FOR PLACING IT, "Placing a trap or a gadget generates Fervour". Slice C, 2026-11-24.
		// A MACHINE THAT IS A TRAP earns the trap-placed rate and raises `trap_placed` since 2026-12-21, with its tags and
		// itself, as `ACataclysmMinion::TellOfATrapPlaced` raises it: "A trap you placed is any trap that a skill of yours puts
		// down, whatever the skill" (the page the owner approved), so Trapsmith's movement speed answers a spike trap, and so
		// does the enchantment "Placing a trap generates a burst of evasion". Until then a War trap raised none.
		// EVERY OTHER MACHINE IS A GADGET (`ACataclysmMinion::IsGadget`): it raises `gadget_placed`, with its tags and
		// itself, as `PlaceSkillGadget` does, and earns the gadget-placed rate.
		if (UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self)))
		{
			const FGameplayTagContainer MachineTags = Machine->TypeTags;
			if (Machine->IsTrap())
			{
				// WHAT IT DEALS MORE FOR THE OLD TRAPS THAT MADE ROOM, its own or its set's, and Precision Placement's reading,
				// as a skill trap's placing takes both. The Saboteur tree edit, 2026-12-21.
				Machine->MadeRoomMorePercent = FMath::Max(Room.MorePercent, TrapsOfThisSetMorePercent);
				Theirs->NoteTrapsMaximumFervourCouldHold(Reserve);
				Theirs->ActOnEvent(FName(TEXT("trap_placed")), &MachineTags,
								   /*EventAmount=*/0.0f, /*bLanded=*/true, Machine);
				FCataclysmWarFervour::GainOnTrapPlaced(Theirs, MachineTags);
				// AND ARMED AS IT IS PLACED, for `trap_armed`: a War trap has no arming step (Baited, V4a, ruled
				// 2026-11-25).
				Machine->AnnounceTrapArmed();
			}
			else
			{
				// STEADY POWER'S EXTRA FIRST, after the machine's own reserve and before the event Overcharge and Overclock
				// act on (the Saboteur rework's slice (b), 2026-12-03).
				Machine->HoldGadgetExtraReserve();
				Theirs->ActOnEvent(FName(TEXT("gadget_placed")), &MachineTags,
								   /*EventAmount=*/0.0f, /*bLanded=*/true, Machine);
				FCataclysmWarFervour::GainOnGadgetPlaced(Theirs, MachineTags);
			}

			// AND `device_placed` FOR EITHER, a War trap included, a judgement: Razor Instincts says "after placing a trap
			// or gadget". The Saboteur's device conditions, 2026-11-25.
			Theirs->ActOnEvent(FName(TEXT("device_placed")), &MachineTags,
							   /*EventAmount=*/0.0f, /*bLanded=*/true, Machine);
		}
		// AND BOLTED ONTO THE NEAREST GADGET WITHIN REACH, AFTER IT IS PLACED AND TOLD (Bolted Together, V5c, BT2). The
		// one it bolted onto is answered; this one is gone, and leaves this skill's list.
		if (ACataclysmMinion* Into = ACataclysmMinion::BoltOnPlacing(Machine))
		{
			Deployed.Remove(Machine);
			Machine = Into;
		}
		DrawWhatRose(Machine);
	}
	return Machine;
}

void UCataclysmDeployableSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// THE GADGET RULE, G3 AS REVISED after window war2-w1: a use that cannot place its set -- the reserve does not fit, or
	// the cost cannot be paid -- moves every gadget to the aimed point instead, at the caster's height and with no range
	// limit (G1). IT PAYS NO COST AND STARTS THE COOLDOWN. Asked before anything is committed, because a cost that cannot
	// be paid is one of the two reasons. Iron Fortress's traps, and every trap, stay where they are.
	bRefusedForRoom = false;
	GadgetsMovedForWantOfRoom = 0;
	if (MovesInsteadOfPlacing(Handle, ActorInfo))
	{
		bRefusedForRoom = true;
		// AND THE COOLDOWN IT STARTS IS A GADGET MOVE'S, which Scrap and Rebuild shortens (2026-12-21). One that ran
		// already, for a skill with a use to spare, was not started by this move and is not.
		UCataclysmAbilitySystemComponent* const Theirs =
			Cast<UCataclysmAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get());
		const bool bRanAlready = Theirs && Theirs->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot));
		CommitAbilityCooldown(Handle, ActorInfo, ActivationInfo, /*ForceCooldown=*/false);
		if (Theirs && !bRanAlready)
		{
			Theirs->NoteGadgetMoveBeganCooldown(Slot);
		}
		if (AActor* Mover = Avatar())
		{
			const FVector Aim = AimPoint();
			GadgetsMovedForWantOfRoom = ACataclysmMinion::MoveEveryGadgetOf(
				Mover, FVector(Aim.X, Aim.Y, Mover->GetActorLocation().Z));
			UE_LOG(LogCataclysm, Log, TEXT("DEPLOY MOVED: '%s' could not place its set and moved %d gadgets, paying no "
										   "cost."), *SkillName, GadgetsMovedForWantOfRoom);
		}
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// THE WHOLE SET HAS TO FIT, OR NONE OF IT GOES DOWN. Issue #1934, ruled 2026-11-25 (Q1): Iron Fortress places five
	// machines in one cast, "so the set reserves 25", and a fortress placed in part is a press that half-works. Asked
	// before anything is placed; the press is spent, as a refused Summon Imp's is.
	int32 Machines = 0;
	for (const FCataclysmMinionSpawn& Kind : Params.Minions)
	{
		Machines += FMath::Max(0, Kind.Count);
	}
	// EACH KIND AT ITS OWN FIGURE since the Saboteur rework's slice (a), 2026-12-02: Iron Fortress's set is two
	// ballistas at 20 and three spike traps at 5, 55 in all.
	const float Whole = FervourReserveOfSet(Self);
	// A SET OF TRAPS ALONE THAT CANNOT FIT, or a gadget set with no gadget standing to move, is refused as before: a
	// gadget set with a gadget to move never reaches here (`MovesInsteadOfPlacing` above).
	const ACataclysmMinion::FTrapRoom Room = ACataclysmMinion::RoomForTraps(Self, Whole, TrapsInTheSet());
	if (!Room.bFits)
	{
		bRefusedForRoom = true;
		const UCataclysmAbilitySystemComponent* Pool =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
		UE_LOG(LogCataclysm, Log,
			TEXT("DEPLOY REFUSED: '%s' places %d machines reserving %.0f Fervour in all, and the pool has no "
				 "room: %s, against a maximum of %.0f. Nothing was placed."),
			*SkillName, Machines, Whole,
			*UCataclysmSkillTemplate::ReservedFervourByKindText(Self), Pool ? Pool->MaximumClassResource() : 0.0f);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}
	// THE OLD TRAPS GO FOR THE WHOLE SET, AND EVERY TRAP OF THE SET DEALS MORE FOR IT: the set is one placing (a judgement).
	Room.ClearTheWay();
	TGuardValue<float> MadeRoomForTheSet(TrapsOfThisSetMorePercent, Room.MorePercent);

	// PUT DOWN WHERE IT WAS AIMED, WHICH IS THE POINT OF THE SHAPE. A deployable
	// with no Range goes at the caster's feet, which is what a spike trap laid
	// underfoot would be.
	DeployLocation = Params.RangeCm > 0.0f
		? AimedPointWithin(ScaledRangeCm())
		: Self->GetActorLocation();
	DrawItsOwnEffects(ECataclysmVisualMoment::Cast, Self->GetActorLocation(), DeployLocation, Self);

	// EVERY KIND THE ROW NAMES, NOT JUST THE FIRST. Iron Fortress writes
	// `Ballista:2, SpikeTrap:3`, and placing only ballistae would be a fortress
	// missing three fifths of itself with nothing to report it.
	//
	// COUNT IS NOT MULTIPLIED IN. The Minions parameter already says how many of
	// each kind. Bolt Turret writes `Count=1` and `Minions=BoltTurret:1`, which
	// is the same number said twice; multiplying them would deploy one turret
	// per turret and quietly double anything that stated both.
	int32 Placed = 0;
	int32 Place = 0;
	const FVector Centre = DeployLocation;
	for (const FCataclysmMinionSpawn& Kind : Params.Minions)
	{
		for (int32 Index = 0; Index < Kind.Count; ++Index, ++Place)
		{
			// ROUND THE PLACE RATHER THAN ALL ON IT, for a row that states a ring: Iron Fortress, "arranged around your
			// position" (2026-12-23). Until then its five stood on one point.
			if (Params.RingRadiusCm > 0.0f)
			{
				DeployLocation = PlaceOnTheRing(Centre, Place, Machines);
			}
			if (DeployOne(Kind.Type))
			{
				++Placed;
			}
		}
	}

	if (Placed == 0)
	{
		// Names nothing. Verbose rather than a warning: a row that names nothing
		// is refused by the generator before it reaches here, and a press the
		// pool has no room for returned above, saying so.
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' deployed nothing."), *SkillName);
	}

	// AND A ROW THAT RECALLS ON A SECOND PRESS KEEPS THE USE RUNNING WHILE ITS GADGETS STAND (WAR-SPR-U-6, 2026-12-19), so
	// a press reaches `InputPressed` rather than the cooldown. See `DeployablePressAgainRecallsStat`.
	bKeyReleasedThisUse = false;
	GadgetsRecalledByThePress = 0;
	if (Placed > 0 && PressAgainRecalls() && !GadgetsStanding().IsEmpty())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(RecallCheckTimer, this, &UCataclysmDeployableSkill::CheckWhatStillStands,
											  RecallCheckSeconds, /*bLoop=*/true);
			return;
		}
	}

	// DELIBERATELY NOT ENDED WITH bWasCancelled. The ability instance holds the
	// list of what is out, and the cap only works if the same instance is used
	// next time, which InstancedPerActor guarantees.
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

FVector UCataclysmDeployableSkill::PlaceOnTheRing(const FVector& Centre, int32 Index, int32 Count) const
{
	const float Step = 360.0f / static_cast<float>(FMath::Max(1, Count));
	const float ToTheFirst = -0.5f * Step * static_cast<float>((Params.Minions.IsEmpty() ? 1 : Params.Minions[0].Count) - 1);
	const FVector Way = AimDirection().RotateAngleAxis(ToTheFirst + Step * static_cast<float>(Index), FVector::UpVector);
	return LaidFrom(Centre, Way, Params.RingRadiusCm);
}

const TCHAR* UCataclysmDeployableSkill::DeployablePressAgainRecallsStat = TEXT("deployable_press_again_recalls");

bool UCataclysmDeployableSkill::PressAgainRecalls() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Iron Fortress's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(DeployablePressAgainRecallsStat), SkillTags, 0.0f) > 0.0f;
}

TArray<ACataclysmMinion*> UCataclysmDeployableSkill::GadgetsStanding()
{
	LivingDeployedCount();
	TArray<ACataclysmMinion*> Standing;
	for (const TObjectPtr<ACataclysmMinion>& Machine : Deployed)
	{
		if (IsValid(Machine) && Machine->IsGadget())
		{
			Standing.Add(Machine);
		}
	}
	Standing.Sort([](const ACataclysmMinion& A, const ACataclysmMinion& B) { return A.SpawnOrder < B.SpawnOrder; });
	return Standing;
}

void UCataclysmDeployableSkill::CheckWhatStillStands()
{
	if (!IsActive())
	{
		return;
	}
	// NOTHING LEFT TO PICK UP, OR THE COOLDOWN IS READY, so the next press is an ordinary use of the skill.
	if (GadgetsStanding().IsEmpty() || CheckCooldown(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), nullptr))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(RecallCheckTimer);
		}
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

void UCataclysmDeployableSkill::InputReleased(const FGameplayAbilitySpecHandle Handle,
											  const FGameplayAbilityActorInfo* ActorInfo,
											  const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);
	bKeyReleasedThisUse = true;
}

void UCataclysmDeployableSkill::InputPressed(const FGameplayAbilitySpecHandle Handle,
											 const FGameplayAbilityActorInfo* ActorInfo,
											 const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	// ANOTHER FRAME OF THE PRESS THAT PLACED THEM is not a second press; nor is a press with no row.
	AActor* Self = Avatar();
	if (!bKeyReleasedThisUse || !IsActive() || !Self || !PressAgainRecalls())
	{
		return;
	}
	bKeyReleasedThisUse = false;

	// EVERY LIVING GADGET OF THIS SKILL, ON THE RING EVERY GADGET MOVE IS LAID ON, round the user on the user's floor, at
	// full health. Traps are not gadgets and stay. The cooldown is not touched.
	const TArray<ACataclysmMinion*> Gadgets = GadgetsStanding();
	const FVector Centre = Self->GetActorLocation();
	const int32 Count = Gadgets.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Radians = 2.0f * UE_PI * static_cast<float>(Index) / static_cast<float>(Count);
		Gadgets[Index]->MoveGadgetTo(
			Centre + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * ACataclysmMinion::GadgetMoveRingRadiusCm);
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Gadgets[Index]))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										 Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		}
	}
	// AND WITH BOLTED TOGETHER HELD, WHAT LANDED WITHIN REACH BOLTS, as after every move.
	ACataclysmMinion::BoltAfterMove(Self, Gadgets);
	GadgetsRecalledByThePress = Count;
	UE_LOG(LogCataclysm, Log, TEXT("'%s' was pressed again: %d gadgets set down round the user at full health."),
		   *SkillName, Count);
}

// ==========================================================================
// Summon -- Summon Imp, Open the Rift
// ==========================================================================

int32 UCataclysmSummonSkill::LivingMinionCount()
{
	// DESTROYED OR DEAD. Issue #1957: a dead minion's body stays in the level
	// until its lifespan ends, and while it did it held a slot, so a summon at
	// the cap could explode a LIVING minion while a corpse went on counting. A
	// corpse leaves the list the moment it dies; the body itself is removed half
	// a second later since issue #1528, by `ACataclysmMinion::HandleDeath`.
	Minions.RemoveAll([](const TObjectPtr<ACataclysmMinion>& Minion)
	{
		return !IsValid(Minion) || UCataclysmSkillEffects::IsDead(Minion);
	});
	return Minions.Num();
}

const TCHAR* UCataclysmSummonSkill::ResummonedAfterSecondsStat =
	TEXT("minion_resummoned_after_seconds");

bool UCataclysmSummonSkill::ScheduleResummon(AActor* Commander, UCataclysmSummonSkill* Skill)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Commander));
	UWorld* World = Commander ? Commander->GetWorld() : nullptr;
	if (!Theirs || !World || !Skill || Skill->Params.bPossess
		|| UCataclysmSkillEffects::IsDead(Commander))
	{
		return false;
	}
	const float After = Theirs->StatForSkill(
		FName(ResummonedAfterSecondsStat), FGameplayTagContainer(), 0.0f);
	if (After <= 0.0f)
	{
		return false;
	}

	FTimerManager& Timers = World->GetTimerManager();
	Theirs->PendingResummons.RemoveAll(
		[&Timers](const FTimerHandle& Handle) { return !Timers.IsTimerActive(Handle); });

	// WEAK TO BOTH, so a summoner or a skill gone by the end of the wait leaves
	// a wait that does nothing rather than one that reaches for freed memory.
	const TWeakObjectPtr<AActor> WeakCommander(Commander);
	const TWeakObjectPtr<UCataclysmSummonSkill> WeakSkill(Skill);
	FTimerHandle Handle;
	Timers.SetTimer(Handle, FTimerDelegate::CreateLambda([WeakCommander, WeakSkill]()
	{
		ResummonNow(WeakCommander.Get(), WeakSkill.Get());
	}), After, /*bLoop=*/false);
	Theirs->PendingResummons.Add(Handle);
	return true;
}

ACataclysmMinion* UCataclysmSummonSkill::ResummonNow(AActor* Commander,
													 UCataclysmSummonSkill* Skill)
{
	if (!IsValid(Commander) || !IsValid(Skill) || UCataclysmSkillEffects::IsDead(Commander))
	{
		return nullptr;
	}
	// `SummonReplacementAt` REFUSES WHEN THE RESERVE HAS NO ROOM, which is the
	// ruling: no room when the wait ends means no minion.
	return Skill->SummonReplacementAt(
		Commander->GetActorLocation() + Commander->GetActorForwardVector() * ResummonDistanceCm);
}

ACataclysmMinion* UCataclysmSummonSkill::SummonReplacementAt(const FVector& Location, bool bBesideAPressedOne)
{
	AActor* Self = Avatar();
	// THE SKILL AS THE PLAYER'S ROWS LEAVE IT NOW (issue #3098): a replacement is made outside any use, often by a
	// summon skill that was never pressed this life, so `Params` may hold no rebuild or an old one.
	const FCataclysmSkillShapeParams Now = CurrentParams();
	if (!Self || Now.bPossess)
	{
		return nullptr;
	}

	// A REPLACEMENT RESERVES WHAT ITS SKILL STATES, ruled 2026-09-30: "at no
	// cost" is the cast, and the row's reserve is held while the minion is out.
	// The lost one has already left the total, so this normally fits; when the
	// maximum fell meanwhile, nothing is summoned.
	const float Reserve = FervourReserveFor(Self, Now, SkillTags, this);
	if (!UCataclysmCommand::HasRoomToReserve(Self, Reserve))
	{
		return nullptr;
	}

	const float Lifetime = Now.Duration > 0.0f ? Now.Duration : 20.0f;
	const FString SummonedType =
		Now.Minions.IsEmpty() ? FString() : Now.Minions[0].Type;

	ACataclysmMinion* Minion = ACataclysmMinion::Spawn(
		Self, Location, Lifetime, Now.bBurns, SummonedType);
	if (Minion)
	{
		Minion->RecordExplosionRadius(Now.RadiusCm);
		Minion->SummonedBy = this;
		RecordTheSkillOn(Minion);
		Minions.Add(Minion);
		// AND RECORDED, WHEN A PRESS RECORDS WHAT RISES (Rise Together's second, raised beside the first during the
		// press). A replacement made outside a press is not. See `SummonJoinedByALineCripplePercentStat`.
		if (bRecordingWhatRises)
		{
			RoseLastUse.Add(Minion);
		}
		UCataclysmCommand::HoldReserve(Self, Minion, Reserve, &SkillTags);

		// AND A REPLACEMENT OF A TAUNTING KIND TAUNTS AS THE ONE IT REPLACES DID. Issue #2885, C3; see `SummonOne`.
		if (Now.bTaunts)
		{
			Minion->BeginTaunting(Now.RadiusCm, ACataclysmMinion::RowTauntEverySeconds);
		}
		DrawWhatRose(Minion, /*bByItself=*/!bBesideAPressedOne);
	}
	return Minion;
}

float UCataclysmSummonSkill::FervourReserveOfOne(const AActor* Commander, const AActor* Taken,
												 const ACataclysmMinion* Standing) const
{
	// ONE ALREADY STANDING IS SHARED AS IT WAS WHEN IT ROSE, and priced by the rarity it took from the remains it was
	// raised on (Grave Robber, 2026-12-21). One with no mark was raised whole, at a Common creature's figure.
	const UCataclysmArmyMark* const Mark = UCataclysmArmyMark::Of(Standing);
	const float SharedBetween = Standing ? (Mark ? FMath::Max(1.0f, Mark->ReserveSharedBetween) : 1.0f) : 0.0f;
	return FervourReserveFor(Commander ? Commander : Avatar(), Params, SkillTags, this, Taken,
							 Mark ? Mark->RaisedAtRarityStep : 0, SharedBetween);
}

const TCHAR* UCataclysmSummonSkill::SummonHealthAndDamageStat = TEXT("summon_health_and_damage");
const TCHAR* UCataclysmSummonSkill::SummonReserveSharedWithStat = TEXT("summon_reserve_shared_with");

float UCataclysmSummonSkill::HealthAndDamageShareOfWhatRises() const
{
	// ON A BASE OF 100, so a `more` row works and two of them multiply (`StatAppliedTo`); `StatForSkill` would work them on
	// the nought this stat holds. ASKED WITH THE SKILL'S OWN TAGS: the row names Exhume's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.01f, Mine->StatAppliedTo(FName(SummonHealthAndDamageStat), SkillTags, 100.0f) / 100.0f)
				: 1.0f;
}

void UCataclysmSummonSkill::RecordTheSkillOn(ACataclysmMinion* Minion) const
{
	if (!Minion)
	{
		return;
	}
	// READ ONCE, WHEN IT IS MADE, as a ground zone's row and factor are when it is laid (`LeaveAZoneFor`). Issue #2764,
	// slice 2b, by the owner's ruling of 2026-11-19 ("Yes, they scale too") and judgement 4: the factor a minion's blow
	// is multiplied by is its skill's level at its summoning, and a level the skill reaches later reaches the next one.
	Minion->SummoningSkillRow = UCataclysmSkillLevels::RowThatLevels(this);
	Minion->LevelFactorOnCreatures = static_cast<float>(UCataclysmSkillLevels::LevelFactorOf(this));

	// A PERMANENT RAISE STANDS UNTIL IT IS DESTROYED. Issue #2885, the Death draft's N1: Barrow Guard, Exhume and Bone
	// Choir, "fight beside you until they are destroyed". `Spawn` refuses a lifetime of nought, so it was given the
	// summon's own and loses it here; the engine's `SetLifeSpan(0)` is "never expires", as a skill gadget's is
	// (`PlaceSkillGadget`). Its reserve is held while it stands and is what limits the army, as a thrall's is.
	// AND IT CARRIES `Minion.Permanent`, WITH ITS HEALTH KEPT LIVE FROM ITS TYPE ROW: the Necromancer's Legion rows require
	// the tag, and their health reaches it as they change (the Death line's finishing slice B, 2026-11-26).
	if (Params.bPermanent)
	{
		UCataclysmNecromancerArmy::MakePermanent(Minion);
	}

	// AND AT A SHARE OF ITS ROW'S HEALTH AND BLOW, WHEN A ROW SAYS SO: Exhume's two Bone Reapers, "each with 40% less health
	// and damage" (DTH-GAX-U-3, 2026-12-21). AFTER `MakePermanent`, which takes its health again with the permanent tag, so
	// the share is of the figure it stands with. Every minion this skill makes, a replacement and a second one included.
	const float Share = HealthAndDamageShareOfWhatRises();
	if (!FMath::IsNearlyEqual(Share, 1.0f))
	{
		UCataclysmNecromancerArmy::RaiseAtAShareOfItsRow(Minion, Share, Share);
	}

	// AND BETWEEN HOW MANY ITS RESERVE IS SHARED, kept for the day its skill gains a level (2026-12-21): it is then priced
	// again as one of so many, whatever is worn by then. See `SummonReserveSharedWithStat`.
	if (const float Between = ReserveSharedBetweenNow(Avatar(), SkillTags); Between > 1.0f)
	{
		if (UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Minion))
		{
			Mark->ReserveSharedBetween = Between;
		}
	}

	// AND WHETHER IT ROSE FROM THE DEAD, which a Death summon skill's minion did and Second Death asks (slice B).
	UCataclysmNecromancerArmy::NoteMadeBy(Minion, SkillTags);

	// AND ITS BLOWS LAY THE ROW'S EFFECT, WHEN THE ROW SAYS SO. Issue #2885, the Death draft's N11: Bone Choir's mages,
	// "every bolt they throw Cripple what they hit, 20% slower for 2 seconds". Each effect the skill itself would lay,
	// for the seconds it would lay it, read now, once; the generator refuses `MinionsLayEffect` with no `Effect`.
	// THROUGH THE ONE FUNCTION A DEPLOYABLE SKILL CALLS TOO (`TeachTheRowsEffectsTo`), since the Saboteur rework's
	// slice (a), 2026-12-02.
	if (Params.bMinionsLayEffect)
	{
		TeachTheRowsEffectsTo(Minion);
	}
}

FGameplayTagContainer UCataclysmSummonSkill::ArrivalBlowTags(const FGameplayTagContainer& RowTags)
{
	FGameplayTagContainer Blow = WithoutDeliveryTags(RowTags);
	const FGameplayTag Minion = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Minion")), /*ErrorIfNotFound=*/false);
	if (Minion.IsValid())
	{
		Blow.AddTag(Minion);
	}
	return Blow;
}

float UCataclysmSummonSkill::ArrivalBlowMinionIncreasePercent() const
{
	const UCataclysmAbilitySystemComponent* Summoner =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Summoner ? Summoner->IncreasesForStat(FName(TEXT("minion_damage")), ArrivalBlowTags(SkillTags)) * 100.0f
					: 0.0f;
}

float UCataclysmSummonSkill::ArrivalBlowMinionMore() const
{
	const UCataclysmAbilitySystemComponent* Summoner =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Summoner)
	{
		return 1.0f;
	}
	// `MultiplierForStatAgainst` answers the increases floored at nought times the "more" multipliers, so the "more"
	// half is that over the first half. The increases join the blow's own sum instead (`ArrivalBlowMinionIncreasePercent`).
	const FName MinionDamage(TEXT("minion_damage"));
	const FGameplayTagContainer Tags = ArrivalBlowTags(SkillTags);
	const float Increases = FMath::Max(0.0f, Summoner->IncreasesForStat(MinionDamage, Tags));
	return Summoner->MultiplierForStatAgainst(MinionDamage, Tags, /*Target=*/nullptr) / (1.0f + Increases);
}

bool UCataclysmSummonSkill::StrikesAsItRises() const
{
	return !Params.bPossess && ArrivalDamagePercent() > 0.0f;
}

const TCHAR* UCataclysmSummonSkill::SummonThrownMetresStat = TEXT("summon_thrown_metres");
const TCHAR* UCataclysmSummonSkill::SummonArrivalDamagePercentStat = TEXT("summon_arrival_damage_percent");

float UCataclysmSummonSkill::ThrownCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS, as `UCataclysmStrikeSkill::ThrownReachCm` is: the row names Summon Imp's tag set,
	// so it reaches that skill and no other.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(SummonThrownMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

// ==========================================================================
// Subjugate's thrall is left alone by its old pack: DEM-STF-U-5
// ==========================================================================

const TCHAR* UCataclysmSummonSkill::ThrallIgnoredByOldPackSecondsStat = TEXT("thrall_ignored_by_old_pack_seconds");

float UCataclysmSummonSkill::IgnoredByOldPackSecondsWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Subjugate's tag set. NEVER BELOW NOUGHT.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(ThrallIgnoredByOldPackSecondsStat), SkillTags, 0.0f))
				: 0.0f;
}

float UCataclysmSummonSkill::ArrivalDamagePercent() const
{
	// THE ROW'S OWN FIGURE FIRST, so Barrow Guard, Bone Choir and Exhume deal what they always dealt.
	if (DamagePercentOverride > 0.0f)
	{
		return DamagePercentOverride;
	}
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(SummonArrivalDamagePercentStat), SkillTags, 0.0f))
				: 0.0f;
}

int32 UCataclysmSummonSkill::StrikeAsItRises()
{
	StruckAsItRose = 0;
	AActor* Self = Avatar();
	if (!Self || !StrikesAsItRises())
	{
		return 0;
	}

	// THE BLOW MAY LAND ROUND AN ENEMY ONCE HEAVIEST BODY TURNS ITS PULL; what rises still rises where it was sent.
	FVector StrikesAt = RiftLocation;
	TArray<AActor*> Struck;
	if (Params.MaxTargets == 1)
	{
		// ONE ENEMY, WITHIN THE ROW'S RANGE OF THE CASTER, THE ONE NEAREST WHERE THE PLAYER IS POINTING: Subjugate's rule
		// (`Possess`), which gives its reasons. Exhume, "hew one enemy within 4 meters".
		TArray<AActor*> InReach = UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, Self->GetActorLocation(), ScaledRangeCm());
		const FVector Aim = AimPoint();
		InReach.Sort([&Aim](const AActor& A, const AActor& B)
		{
			return FVector::DistSquared(A.GetActorLocation(), Aim) < FVector::DistSquared(B.GetActorLocation(), Aim);
		});
		if (!InReach.IsEmpty())
		{
			Struck.Add(InReach[0]);
			// "AT ITS FEET": what this row raises rises where the enemy it hewed stands.
			RiftLocation = InReach[0]->GetActorLocation();
		}
	}
	else
	{
		// A RING ROUND WHERE IT RISES: Barrow Guard's "every enemy within 5 meters", at the caster's feet; Bone Choir's
		// at the point it was aimed.
		StrikesAt = GatherBeforeTheStrike(RiftLocation);
		Struck = UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, StrikesAt, ScaledRadiusCm(), Params.MaxTargets);
	}

	// A BURST THAT IS ONE OF SEVERAL COPIES IN A USE LEAVES OUT WHAT ANOTHER OF THEM STRUCK, unless the skill can shotgun
	// (Bone Choir's two bursts, DTH-STF-U-4, ruled 2026-12-19). See `SummonJoinedByALineCripplePercentStat`.
	const TArray<TWeakObjectPtr<AActor>> StruckBefore(StruckByTheBursts);
	if (bBurstsAreCopies)
	{
		if (!CanShotgun())
		{
			Struck.RemoveAll([this](const AActor* One) { return StruckByTheBursts.Contains(One); });
		}
		for (AActor* One : Struck)
		{
			StruckByTheBursts.AddUnique(One);
		}
	}

	// THE BLOW IS SEEN WHETHER OR NOT IT REACHES ANYBODY: toward the one enemy it hews, or as wide as the ring it strikes.
	if (Params.MaxTargets == 1)
	{
		const FVector HewsAt = Struck.IsEmpty() ? AimedPointWithin(ScaledRangeCm()) : Struck[0]->GetActorLocation();
		DrawItsOwnEffects(ECataclysmVisualMoment::Way, Self->GetActorLocation(), HewsAt);
	}
	else
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, StrikesAt, StrikesAt);
	}

	if (Struck.IsEmpty())
	{
		return 0;
	}

	// PRICED AS MINION DAMAGE, ruled by the owner on 2026-12-09: the blow and its curse carry `ArrivalBlowTags`, so no
	// row scoped to a delivery tag reaches them. The summoner's increased minion damage joins the blow's increases as the
	// increase a use spent does (`FCataclysmHitDelivery::IncreasedDamageSpentPercent`, summed with the bought increase in
	// one bracket by `ApplyHit`), and its "more" multipliers multiply the whole blow as the effectiveness a use spent
	// does (`FCataclysmHitDelivery::DamageMultiplierSpent`).
	//
	// NOT THE BOUGHT SUM. `HitTargets` begins the attack, and beginning one writes that sum afresh (`BeginAttackOn`), so an
	// increase added to it here was thrown away; the first Unreal run of the test measured the blow at 300 against 600.
	// The two spent figures are put back as soon as the blow is dealt, so the curse below reads what it read before, and
	// the tags when this function returns.
	const FGameplayTagContainer RowTags = SkillTags;
	const bool bAnArea = StrikesAnArea();
	const float SpentIncreaseBefore = LastNextUseIncreasePercent;
	const float SpentMoreBefore = LastNextUseMoreMultiplier;
	const auto PutTheSpentFiguresBack = [this, SpentIncreaseBefore, SpentMoreBefore]()
	{
		LastNextUseIncreasePercent = SpentIncreaseBefore;
		LastNextUseMoreMultiplier = SpentMoreBefore;
	};
	ON_SCOPE_EXIT
	{
		SkillTags = RowTags;
		PutTheSpentFiguresBack();
	};
	SkillTags = ArrivalBlowTags(RowTags);
	LastNextUseIncreasePercent = SpentIncreaseBefore + ArrivalBlowMinionIncreasePercent();
	LastNextUseMoreMultiplier = SpentMoreBefore * ArrivalBlowMinionMore();

	// THE BLOW, THEN THE CURSE ON WHAT IT LANDED ON, as `UCataclysmStrikeSkill::SwingOnce` orders them. AT THE ROW'S OWN
	// FIGURE when it states one, as it always was (-1 asks `GetDamagePercent`, which answers it); AND AT A ROW'S
	// `summon_arrival_damage_percent` OTHERWISE, which `GetDamagePercent` would not answer: it would answer the slot's.
	{
		// WHETHER IT IS AN AREA SKILL IS ASKED OF THE ROW'S OWN TAGS, since the blow carries others.
		const float RisesFor = DamagePercentOverride > 0.0f ? -1.0f : ArrivalDamagePercent();
		FCataclysmAreaStrike RisingHere(*this, AreaFor(StrikesAt, ScaledRadiusCm(), Params.MaxTargets), RisesFor, Params.MaxTargets,
										bAnArea);
		RisingHere.MayNotStrike = [this, &StruckBefore](AActor* One)
		{
			if (bBurstsAreCopies && !CanShotgun() && StruckBefore.Contains(One))
			{
				return true;
			}
			StruckByTheBursts.AddUnique(One);
			return false;
		};
		HitTargets(Struck, RisesFor);
	}
	PutTheSpentFiguresBack();
	TArray<AActor*> Landed;
	for (AActor* Target : Struck)
	{
		if (BlowLandedOn(Target))
		{
			ApplyNamedEffectsTo(Target);
			Landed.Add(Target);
		}
	}
	DrawOnTheStruck(Landed, StrikesAt);
	StruckAsItRose = Struck.Num();
	return StruckAsItRose;
}

UCataclysmSummonSkill* UCataclysmSummonSkill::FirstHeldSummonSkill(AActor* Commander)
{
	UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Commander);
	if (!Theirs)
	{
		return nullptr;
	}
	for (const FGameplayAbilitySpec& Spec : Theirs->GetActivatableAbilities())
	{
		UCataclysmSummonSkill* Held = Cast<UCataclysmSummonSkill>(Spec.GetPrimaryInstance());
		if (Held && !Held->Params.bPossess)
		{
			return Held;
		}
	}
	return nullptr;
}

const TCHAR* UCataclysmSummonSkill::KillSpawnsMinionStat = TEXT("minion_kill_spawns_minion");

ACataclysmMinion* UCataclysmSummonSkill::SpawnOneAtAKill(AActor* Killer, const FVector& Where)
{
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Killer));
	// NOTHING FOR A DEAD KILLER, as `ResummonNow` makes nothing for a dead summoner: a damage over time tick can kill
	// after its applier has died.
	if (!Theirs || !IsValid(Killer) || UCataclysmSkillEffects::IsDead(Killer)
		|| Theirs->StatForSkill(FName(KillSpawnsMinionStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return nullptr;
	}
	UCataclysmSummonSkill* Skill = FirstHeldSummonSkill(Killer);
	return Skill ? Skill->SummonReplacementAt(Where) : nullptr;
}

bool UCataclysmSummonSkill::Possess()
{
	bTookIt = false;
	bRefusedForRoom = false;
	ReleasedToMakeRoom = 0;

	AActor* Self = Avatar();
	if (!Self)
	{
		// EVERY REFUSAL IN THIS FUNCTION SAYS WHY, INCLUDING THE ONES THAT SHOULD
		// NOT HAPPEN. Issue #1519: three of the five exits returned false in
		// silence, so a verbose run and a console command together still could not
		// say which of them a failing cast took. The two that did log were the two
		// that were ruled out, which left the real cause unnamed.
		UE_LOG(LogCataclysm, Log,
			TEXT("TAKE REFUSED: '%s' ran with no avatar, so it searched for nothing."),
			*SkillName);
		return false;
	}

	// ONE ENEMY, WITHIN THE ROW'S RANGE OF THE CASTER, THE ONE NEAREST WHERE THE
	// PLAYER IS POINTING. Issue #1529. Subjugate states `MaxTargets=1` and "an
	// enemy up to 15 meters away".
	//
	// THE DEBUFF TEMPLATE'S RULE, COPIED. `UCataclysmDebuffSkill::ActivateAbility`
	// gives the reasons: a small circle at the aim point took nobody when the
	// cursor was a metre off an enemy, and with no cursor at all the aim ran out
	// to the full range and found empty ground. Range bounds who can be reached
	// and the cursor only decides which of those is taken. This searched a
	// three metre circle at the aim point until 2026-10-02, so a cast at ground
	// beside an enemy took nobody.
	//
	// THE GENRE AGREES ON WHAT, NOT ON HOW. Diablo 2's Conversion and Path of
	// Exile's Dominating Blow both act on the enemy the player's own attack
	// hits; this game aims at the ground under the cursor, so "the enemy
	// pointed at" is turned into "the enemy nearest the cursor". A judgement,
	// ruled by the coordinating session; `docs/DECISIONS.md` has the sources.
	TArray<AActor*> Targets = UCataclysmTargeting::FindEnemiesInSphere(
		GetWorld(), Self, Self->GetActorLocation(), ScaledRangeCm());

	const FVector Aim = AimPoint();
	Targets.Sort([&Aim](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Aim)
			 < FVector::DistSquared(B.GetActorLocation(), Aim);
	});

	const int32 Cap = FMath::Max(1, Params.MaxTargets);
	if (Targets.Num() > Cap)
	{
		Targets.SetNum(Cap);
	}

	if (Targets.IsEmpty())
	{
		// Nobody within range. The skill was spent, which is the same answer
		// every other aimed skill gives for a miss.
		//
		// IT NAMES THE SIZE OF WHAT IT SEARCHED, WHICH IS THE WHOLE POINT OF THE
		// LINE. Issue #1519 was a search that ran at a size of zero and could
		// take nobody, and a miss and a search of no size are the same silence
		// without the number. Since issue #1529 the size is the range.
		UE_LOG(LogCataclysm, Log,
			TEXT("TAKE REFUSED: '%s' found no enemy within %.0fcm of the caster, so it took "
				 "nobody."),
			*SkillName, ScaledRangeCm());
		return false;
	}

	AActor* Target = Targets[0];

	// WHAT THIS THRALL WOULD RESERVE: THE ROW'S FIGURE FOR A COMMON, RAISED BY THE TARGET'S RARITY. The owner's ruling of
	// 2026-11-24, "Reserve grows with rarity": "A Herald thrall takes most of your pool, so it is a choice between one
	// monster and an army." Read once, for the target, before the blow, and used by every question below: whether room
	// can be made, how much is released to make it, the refusal, and what the thrall holds back once taken.
	const float ThrallReserve = FervourReserveFor(Self, Params, SkillTags, this, Target);

	// AND A TARGET IT COULD TAKE IS NOT KILLED BY THE BLOW: IT IS TAKEN INSTEAD. Issue #2856, the owner's ruling of
	// 2026-11-22: "ok, well it should still take them even if it would kill". Asked BEFORE the blow, of everything but
	// the blow's own outcome -- each reason `UCataclysmCommand::Subjugate` refuses for, and the room in the pool, the
	// same two questions asked again below -- and when nothing refuses, the target is held alive for the blow: a write
	// that would empty its health leaves one point (`UCataclysmVitalAttributeSet::PreAttributeChange`, beside the
	// Unholy Sigil's hold). One point is under the health threshold, so the judgement below takes it.
	//
	// A JUDGEMENT, OF HOW TO BUILD THE RULING: the blow stops at one health on such a target, rather than the take being
	// decided before the damage. The blow's outcome is resolved inside the target's own attribute set -- evasion, block,
	// armour, every shield -- and cannot be known before it lands, while a hold at one is the shape the sigil already
	// uses. So the blow still lands in full on everything else: a boss, a creature already ours, a dead one, and every
	// target when the pool has no room and releasing cannot make any, which the blow may kill as before.
	//
	// AROUND THE BLOW AND ONLY THE BLOW, and everything it sets off before it returns: a burn's first tick, a row's
	// answer to the hit. A weak pointer, so a target something else removed during the blow is not written to.
	//
	// ROOM THAT RELEASING THE OLDEST CAN MAKE COUNTS AS ROOM, since the owner's ruling of 2026-11-24, "Replace the
	// oldest": a pool with no room no longer refuses a take that releasing can make room for (below), so such a target
	// is one it could take and is held too.
	TWeakObjectPtr<ACataclysmCharacterBase> HeldForTheTake;
	if (UCataclysmCommand::WhySubjugateRefuses(Self, Target) == ECataclysmSubjugateRefusal::None
		&& UCataclysmCommand::RoomCanBeMadeForAThrall(Self, ThrallReserve))
	{
		HeldForTheTake = Cast<ACataclysmCharacterBase>(Target);
	}
	if (ACataclysmCharacterBase* Held = HeldForTheTake.Get())
	{
		Held->bHeldAliveForATake = true;
	}

	// THE BLOW FIRST, AND EVERYTHING ABOUT WHETHER IT CAN BE TAKEN IS JUDGED
	// AFTER IT. "If the BLOW LEAVES IT below half health you take it
	// permanently": the health that matters is what is left when the damage has
	// landed, not what it had when the skill was pressed. `HitTargets` also
	// carries the row's `Burn=1`, so "setting it alight" comes with it.
	HitTargets(Targets);
	// AND THE ROW'S NAMED EFFECTS ON WHAT IT LANDED ON, as every other strike lays them after its blow, while the target is
	// still held alive for the take. Issue #3098, ruled by the coordinating session 2026-12-05: until then the possession
	// blow laid none. Subjugate states none, so nothing it does changes.
	TArray<AActor*> Landed;
	for (AActor* Struck : Targets)
	{
		if (BlowLandedOn(Struck))
		{
			Landed.Add(Struck);
			ApplyNamedEffectsTo(Struck);
		}
	}
	// AND THE BLOW IS SEEN ON WHOM IT LANDED, taken or not: burning chains wrap it (2026-12-23).
	DrawOnTheStruck(Landed, CastOrigin());

	if (ACataclysmCharacterBase* Held = HeldForTheTake.Get())
	{
		Held->bHeldAliveForATake = false;
	}

	// THE THRESHOLD IS A SHARE OF MAXIMUM HEALTH, the same reading the stun's
	// threshold takes and for the same reason: what matters is whether the blow
	// was a real blow for that creature, and a Common enemy and a Rare one do not
	// have the same numbers.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Target);
	if (!AbilitySystem)
	{
		// THE BLOW HAS ALREADY LANDED BY HERE, so this is not a miss: it is a
		// creature whose health cannot be read at all. Worth naming, because it
		// looks exactly like the health threshold refusing from outside.
		UE_LOG(LogCataclysm, Log,
			TEXT("TAKE REFUSED: '%s' hit '%s', which has no ability system, so its health could "
				 "not be read and it could not be taken."),
			*SkillName, *Target->GetName());
		return false;
	}

	const float Health = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float MaxHealth = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute());

	// THE ROW'S OWN THRESHOLD. Dominion's 15 points on top of it went with the owner's Ritualist tree edit of 2026-12-20.
	const float ThresholdPercent = Params.HealthThresholdPercent;

	if (MaxHealth <= 0.0f
		|| Health > MaxHealth * ThresholdPercent / 100.0f)
	{
		// IT SURVIVED TOO WELL. The row makes this the ordinary outcome against
		// anything healthy, which is what stops Subjugate being a button that
		// takes whatever it is pointed at.
		// AT `Log` SINCE ISSUE #2801, as every outcome of a cast here is: one line a cast, which a play log holds.
		UE_LOG(LogCataclysm, Log,
			TEXT("TAKE REFUSED: '%s' left '%s' at %.0f of %.0f health, above the %.0f%% it "
				 "must be under to be taken."),
			*SkillName, *Target->GetName(), Health, MaxHealth, ThresholdPercent);
		return false;
	}

	// AND THE POOL HAS TO HAVE ROOM. "Holding a thrall reserves 30 Fervour, so
	// your army is only as large as your pool." Asked before the taking rather
	// than after, so a refusal leaves the creature exactly as the blow left it
	// rather than taking it and giving it back.
	//
	// AND WHEN IT HAS NONE, THE OLDEST IS RELEASED TO MAKE IT. Issue #2856, the owner's ruling of 2026-11-24, "Replace
	// the oldest": "the oldest minion (an Imp or thrall) is released to make room, and the take happens". Only once
	// nothing else would refuse the take -- the threshold was judged above and the command's own reasons are asked here
	// -- so nothing is released for a take that is then refused; and only when releasing can make room at all
	// (`UCataclysmCommand::ReleaseOldestForAThrall` asks). Each release logs its own line in the command.
	// AND THE TARGET IS HELD ALIVE AGAIN WHILE THEY GO, since under Made Room each detonates as it goes (2026-12-21).
	if (!UCataclysmCommand::HasRoomForAnotherThrall(Self, ThrallReserve)
		&& UCataclysmCommand::WhySubjugateRefuses(Self, Target) == ECataclysmSubjugateRefusal::None)
	{
		ReleasedToMakeRoom = UCataclysmCommand::ReleaseOldestForAThrall(
			Self, ThrallReserve, /*BeingTaken=*/Target, /*TakenWith=*/this);
	}
	if (!UCataclysmCommand::HasRoomForAnotherThrall(
			Self, ThrallReserve))
	{
		bRefusedForRoom = true;
		const UCataclysmAbilitySystemComponent* Pool =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
		UE_LOG(LogCataclysm, Log,
			TEXT("TAKE REFUSED: '%s' has no room for a thrall reserving %.0f after releasing %d, so "
				 "'%s' was left where it was: %s, against a maximum of %.0f."),
			*SkillName, ThrallReserve, ReleasedToMakeRoom,
			*Target->GetName(), *UCataclysmSkillTemplate::ReservedFervourByKindText(Self),
			Pool ? Pool->MaximumClassResource() : 0.0f);
		return false;
	}

	bTookIt = UCataclysmCommand::Subjugate(Self, Target);
	if (!bTookIt)
	{
		// THE COMMAND'S OWN REFUSAL, NAMED BY WHICH OF ITS REASONS HOLDS. Issue #2801. Asked here rather than inside
		// `UCataclysmCommand::Subjugate`, which answers only true or false; the health and the room were judged above.
		// EVERY REASON IT CAN REFUSE FOR, AND THE ONE IT DID, since issue #2856: this line named three of the six by
		// asking them again for itself, so a creature the blow had killed printed "no" for all three and its real reason
		// nowhere. Both now come from `UCataclysmCommand::WhySubjugateRefuses`'s list, which `Subjugate` refuses by.
		UE_LOG(LogCataclysm, Log,
			TEXT("TAKE REFUSED: '%s' could not take '%s', refused as %s: %s."),
			*SkillName, *Target->GetName(),
			UCataclysmCommand::SubjugateRefusalName(UCataclysmCommand::WhySubjugateRefuses(Self, Target)),
			*UCataclysmCommand::SubjugateRefusalsText(Self, Target));
	}
	if (bTookIt)
	{
		UE_LOG(LogCataclysm, Log, TEXT("TAKE: '%s' took '%s', reserving %.0f."), *SkillName, *Target->GetName(),
			   ThrallReserve);
		// THE THRALL NOW HOLDS ITS SHARE OF THE POOL BACK, and the spendable
		// Fervour drops at once. Issue #1160.
		// Held through `HoldReserve`, which raises Bound Offering's spend (the Death trees' slice C3b).
		if (ACataclysmCharacterBase* Thrall = Cast<ACataclysmCharacterBase>(Target))
		{
			UCataclysmCommand::HoldReserve(Self, Thrall, ThrallReserve, &SkillTags);
		}
		// AND THIS SKILL'S ROW AND LEVEL FACTOR, READ ONCE, AT THE TAKE. Issue #2764, slice 2b, by judgement 3 ("Subjugate's
		// thralls credit Subjugate") and the owner's ruling of 2026-11-19 ("Yes, they scale too"): while it is commanded,
		// what the thrall's blows take from a creature credits this row and is multiplied by this factor, in
		// `UCataclysmSkillEffects::ApplyHit`, which every blow a thrall deals passes through.
		if (ACataclysmEnemyCharacter* Taken = Cast<ACataclysmEnemyCharacter>(Target))
		{
			Taken->TakenBySkillRow = UCataclysmSkillLevels::RowThatLevels(this);
			Taken->TakenLevelFactorOnCreatures = static_cast<float>(UCataclysmSkillLevels::LevelFactorOf(this));
			// AND ITS OLD PACK STILL COUNTS IT ONE OF THEIRS FOR THE ROW'S SECONDS, for a row of
			// `ThrallIgnoredByOldPackSecondsStat` (DEM-STF-U-5, 2026-12-19). Its `PackGroup` is kept by the take, so the
			// stamp is the whole of it. Nought, no stamp, for every take no row reaches.
			const float IgnoredFor = IgnoredByOldPackSecondsWithRows();
			const UWorld* World = Taken->GetWorld();
			Taken->IgnoredByOldPackUntilSeconds = IgnoredFor > 0.0f && World ? World->GetTimeSeconds() + IgnoredFor : -1.0;
			FCataclysmSkillVisuals::BeginOnTheCommanded(*Self, *Taken);
		}
		UCataclysmCommand::ClampFervourToSpendable(Self);
	}
	return bTookIt;
}

ACataclysmMinion* UCataclysmSummonSkill::SummonOne()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}

	// NO COUNT CAP, AND NOTHING IS DESTROYED TO MAKE ROOM. Issue #2787: the owner's ruling of 2026-11-20 removed every
	// count cap on what reserves the class resource ("that's limiting on its own"), Summon Imp's three included, and
	// "Summoning a fourth destroys the oldest, which explodes" with it ("Drop it with the cap"). The pool is the
	// limit: a press is refused, with nothing made and nothing destroyed, when it cannot hold the new imp's reserve
	// (issue #1934, ruling R1).
	//
	// AND GRAVEFINDER'S REMAINS, CHOSEN BEFORE THE RESERVE IS HELD: the Death finish's slice D (2026-11-26). The nearest of
	// the caster's own remains within its reach of where this rises that the pool has room to raise it on: Bone-Bound lowers
	// what such a minion reserves, so it can fit where one off them would not, and Grave Robber (2026-12-21) raises it with
	// the dead creature's rarity, so nearer remains can cost too much where others do not. WITH NONE THAT FITS IT RISES AS
	// USUAL, at the plain figure.
	const auto ReserveOn = [this, Self](const ACataclysmRemainsMarker* Remains)
	{
		return UCataclysmRemains::ReserveOnRemains(
			Self, FervourReserveFor(Self, Params, SkillTags, this, /*Taken=*/nullptr,
									UCataclysmRemains::RarityTakenFrom(Self, Remains)));
	};
	ACataclysmRemainsMarker* RisesOn = UCataclysmRemains::ChooseToRaiseOn(
		Self, RiftLocation, [Self, &ReserveOn](const ACataclysmRemainsMarker* Each)
		{ return UCataclysmCommand::HasRoomToReserve(Self, ReserveOn(Each)); });
	const float Reserve = RisesOn ? ReserveOn(RisesOn) : FervourReserveFor(Self, Params, SkillTags, this);
	if (!UCataclysmCommand::HasRoomToReserve(Self, Reserve))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("'%s' has no room in its pool for another reserving %.0f Fervour."),
			*SkillName, Reserve);
		return nullptr;
	}

	const float Lifetime = Params.Duration > 0.0f ? Params.Duration : 20.0f;

	// WHAT IT SUMMONS, WHICH THIS COULD NOT SAY BEFORE ISSUE #622. The row's
	// Minions parameter names it -- Summon Imp writes `Imp:1` and Cinder Swarm
	// writes `Mote:2` -- and until that parameter could be parsed at all, every
	// summon in the game spawned the same creature carrying the same
	// compile-time constants.
	//
	// THE FIRST TYPE, BECAUSE A SUMMON NAMES EXACTLY ONE. All three summoning
	// skills in game/Data/WeaponSkills.csv name a single kind. Producing more
	// than one kind at once is what Iron Fortress does, and that is the
	// Deployable shape with its own template.
	const FString SummonedType =
		Params.Minions.IsEmpty() ? FString() : Params.Minions[0].Type;

	ACataclysmMinion* Minion = ACataclysmMinion::Spawn(
		Self, RisesOn ? RisesOn->GetActorLocation() : RiftLocation, Lifetime, Params.bBurns, SummonedType);
	if (Minion)
	{
		// WHAT ITS DEATH WOULD EXPLODE FOR, TOLD NOW WHILE THE ROW IS IN HAND.
		// Issue #1515. A dead minion cannot reach this ability to ask for them.
		// `minion_explodes_on_death` on the summoner is what decides whether
		// they are ever used.
		Minion->RecordExplosionRadius(Params.RadiusCm);
		Minion->SummonedBy = this;
		RecordTheSkillOn(Minion);
		Minions.Add(Minion);
		if (bRecordingWhatRises)
		{
			RoseLastUse.Add(Minion);
		}

		// "EACH IMP RESERVES 10 FERVOUR WHILE IT IS OUT." Issue #1934. Held through `HoldReserve`, which raises Bound
		// Offering's spend (the Death trees' slice C3b).
		UCataclysmCommand::HoldReserve(Self, Minion, Reserve, &SkillTags);

		// AND RAISED ON THE REMAINS GRAVEFINDER CHOSE: its tag (Raised on Bones), the dead creature's rarity (Grave Robber),
		// the event (Bone Fuse's Fervour) and the remains consumed unless Two From One keeps them. The Death finish's slice D.
		if (RisesOn)
		{
			UCataclysmRemains::RaiseOn(Self, Minion, RisesOn);
		}

		// AND IT TAUNTS THE ENEMIES NEAR IT, WHEN THE ROW SAYS SO, from the moment it rises and once a second after.
		// Issue #2885, C3: Shallow Graves' husks, "every enemy within 4 meters of a husk turns on it and attacks it".
		// The row's own radius, as the explosion radius above is.
		if (Params.bTaunts)
		{
			Minion->BeginTaunting(Params.RadiusCm, ACataclysmMinion::RowTauntEverySeconds);
		}

		// AND THE USE MAY RAISE ONE MORE: Teeming Grave (the finishing of the Death Cataclysm), ROLLED ONCE A USE, at the
		// first minion the use raises, as the coordinating session ruled at the bundle's assembly on 2026-11-26: "Each
		// time a summon skill raises minions ... one more".
		if (!bExtraRaiseRolledThisUse && !bRaisingOneMore)
		{
			bExtraRaiseRolledThisUse = true;
			RaiseOneMoreIfRolled(Minion);
		}
		DrawWhatRose(Minion);

		// AND RISE TOGETHER'S ROLL FOR A SECOND BESIDE IT, for a permanent minion: the Death line's finishing slice B
		// (2026-11-26). Nothing for any other row or a commander with no such row.
		UCataclysmNecromancerArmy::RollToRaiseASecond(Self, this, Minion);
	}
	return Minion;
}

ACataclysmMinion* UCataclysmSummonSkill::RaiseOneMoreIfRolled(const ACataclysmMinion* Raised)
{
	// ONE MORE AND NO CHAIN: the one this raises does not roll again, or a high chance would raise without end.
	if (bRaisingOneMore || !IsValid(Raised))
	{
		return nullptr;
	}
	AActor* Self = Avatar();
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
	if (!Mine)
	{
		return nullptr;
	}

	// THE SKILL'S TAGS AND THE RAISED MINION'S, so a row naming a kind of minion reaches only it. Teeming Grave ("Each
	// time a summon skill raises minions, it has an 8% chance per point to raise one more"), ROLLED ONCE A USE: the
	// caller, `SummonOne`, asks only at the first minion each use raises. The coordinating session's ruling of
	// 2026-11-26 at the bundle's assembly; see `docs/DECISIONS.md`.
	FGameplayTagContainer Asked = SkillTags;
	Asked.AppendTags(Raised->TypeTags);
	const float Chance = Mine->StatForSkill(FName(UCataclysmDetonation::ExtraRaiseChanceStat), Asked, 0.0f);
	if (Chance <= 0.0f || (Chance < 100.0f && FMath::FRand() * 100.0f >= Chance))
	{
		return nullptr;
	}

	// RAISED AS THE FIRST WAS, so the pool must hold its reserve too; a refusal raises nothing.
	TGuardValue<bool> Guard(bRaisingOneMore, true);
	ACataclysmMinion* More = SummonOne();
	if (More)
	{
		++ExtraMinionsRaised;
		UE_LOG(LogCataclysm, Display, TEXT("'%s' raised one more %s (a %.0f%% chance)."), *SkillName, *More->TypeName,
			   Chance);
	}
	return More;
}

void UCataclysmSummonSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	// A NEW USE, WHICH MAY ROLL ONCE FOR ONE MORE (Teeming Grave; `RaiseOneMoreIfRolled`).
	bExtraRaiseRolledThisUse = false;

	if (!Avatar())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// ITS BLOW AND WHAT RISES WAIT FOR THE BODY, as a strike, a shot and a curse do (the coordinating session's ruling of 2026-12-23). Not
	// from a trap or a gadget, whose use waits for nobody's body: `SecondsUntilTheSwingConnects`.
	WhenTheSwingConnects([this]() { SummonAtTheBlow(); });
}

void UCataclysmSummonSkill::SummonAtTheBlow()
{
	const auto Done = [this](bool bCancelled = false)
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, bCancelled);
	};
	AActor* Self = Avatar();
	if (!Self)
	{
		Done(/*bCancelled=*/true);
		return;
	}

	// A SUMMON ROW THAT TAKES RATHER THAN MAKES LEAVES HERE. The Staff's
	// Subjugate: "drive your will into an enemy up to 15 meters away for 300%
	// weapon damage, setting it alight. If the blow leaves it below half health
	// you take it permanently."
	//
	// IT IS A SUMMON SHAPE AND SUMMONS NOTHING, WHICH IS THE RIGHT SHAPE ANYWAY.
	// What the row produces is a creature fighting for the caster, and that is
	// what this shape is for; where it comes from -- torn out of a rift or taken
	// off the other side -- is the difference, and it is one branch rather than a
	// ninth template. Everything below this assumes a rift and a spawn, and a
	// possession has neither.
	if (Params.bPossess)
	{
		DrawItsOwnEffects(ECataclysmVisualMoment::Cast, Self->GetActorLocation(), AimedPointWithin(ScaledRangeCm()), Self);
		Possess();
		Done();
		return;
	}

	// A rift is torn at a place and stays there. Summon Imp has no Range, so its
	// imps appear at the caster.
	//
	// UNLESS A ROW THROWS IT: then at the aimed point within the row's reach, after a lobbed flight. Summon Imp's skill
	// enchantment (DEM-STF-S-6, accepted 2026-12-13): "the imp lands at the aimed point up to 12 meters away".
	const float ThrowsCm = ThrownCm();
	RiftLocation = ThrowsCm > 0.0f
		? AimedPointWithin(ThrowsCm)
		: Params.RangeCm > 0.0f
			? AimedPointWithin(ScaledRangeCm())
			: Self->GetActorLocation();
	DrawItsOwnEffects(ECataclysmVisualMoment::Cast, Self->GetActorLocation(), RiftLocation, Self);

	// THE BURST AND THE RAISE WAIT FOR THE LANDING (ruled Q1 of batch 7, 2026-12-13). The use ends now and keeps no other
	// skill waiting; the instance, which is per actor, is still there when the shot lands. A row spawning over time is
	// not thrown: no summon that does is reached by the line.
	const bool bSpawnsOverTimeAtAll = Params.Interval > 0.0f && Params.Duration > 0.0f;
	if (ThrowsCm > 0.0f && !bSpawnsOverTimeAtAll && ThrowTheSummon())
	{
		Done();
		return;
	}

	UWorld* World = Self->GetWorld();

	// Open the Rift spawns over time; Summon Imp spawns Count at once.
	const bool bSpawnsOverTime =
		Params.Interval > 0.0f && Params.Duration > 0.0f && World;

	// AND A ROW THAT LETS THE MINIONS OUT BY THE CASTER'S HITS OPENS NOTHING ON THE GROUND (Grave Mouth, DTH-STF-S-6): no
	// spawn timer, no ground and no strike at the point; only the closing, at the row's `Duration`. The minions come
	// from `ReleaseAtTheStruck`.
	bReleasedByHitsThisUse = bSpawnsOverTime && ReleasedByYourHitsWithRows();
	if (bReleasedByHitsThisUse)
	{
		World->GetTimerManager().SetTimer(
			CollapseTimer, this, &UCataclysmSummonSkill::Collapse,
			Params.Duration, /*bLoop=*/false);
		return;
	}

	if (bSpawnsOverTime)
	{
		// AND A ROW THAT STATES ITS OWN DAMAGE STRIKES AS IT RISES, BEFORE ANYTHING RISES (below for every other row).
		StrikeAsItRises();

		// "Lasts 10 seconds, burns every enemy within 6 meters."
		LeaveGroundAt(RiftLocation);
		FCataclysmSkillVisuals::EndLasting(RiftEffects);
		RiftEffects = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::Open,
															RiftLocation, ScaledRadiusCm());

		World->GetTimerManager().SetTimer(
			SpawnTimer, this, &UCataclysmSummonSkill::SpawnTick,
			Params.Interval, /*bLoop=*/true, /*InFirstDelay=*/Params.Interval);
		World->GetTimerManager().SetTimer(
			CollapseTimer, this, &UCataclysmSummonSkill::Collapse,
			Params.Duration, /*bLoop=*/false);
		return;
	}

	StrikeAndRaiseAtTheRift();

	// DELIBERATELY NOT ENDED. The ability instance is what holds the minion
	// list, and ending it is fine -- the list lives on the instance, which is
	// per actor and outlives the activation -- but the cap only works if the
	// same instance is used next time, which InstancedPerActor guarantees.
	Done();
}

const TCHAR* UCataclysmSummonSkill::SummonRisesAtEnemiesPinSecondsStat = TEXT("summon_rises_at_enemies_pin_seconds");

float UCataclysmSummonSkill::RisesAtEnemiesPinSeconds() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Shallow Graves' tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(SummonRisesAtEnemiesPinSecondsStat), SkillTags, 0.0f))
				: 0.0f;
}

void UCataclysmSummonSkill::StrikeAndRaiseAtTheRift()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return;
	}

	// AND A ROW THAT STATES ITS OWN DAMAGE STRIKES AS IT RISES, BEFORE ANYTHING RISES. Issue #2885, the Death draft's
	// N2: Barrow Guard's and Bone Choir's burst, Exhume's hewn enemy, at whose feet the Reaper then rises. Nothing for
	// a row stating no damage of its own, which is every summon before slice DS2, unless a row gives it a burst
	// (`summon_arrival_damage_percent`, DEM-STF-S-6).
	//
	// AND WHEN A ROW JOINS WHAT RISES BY A LINE, AT THE CASTER'S FEET AS WELL AS AT THE POINT, the two bursts copies of
	// one another, so each enemy is struck by the first that reaches it (Bone Choir's skill enchantment, DTH-STF-U-4,
	// ruled 2026-12-19). See `SummonJoinedByALineCripplePercentStat`.
	const float LineCripplePercent = JoinedByALineCripplePercent();
	const bool bJoinedByALine = LineCripplePercent > 0.0f;
	const FVector Feet = Self->GetActorLocation();
	RoseLastUse.Reset();
	LinesLastUse.Reset();
	if (bJoinedByALine)
	{
		TGuardValue<bool> Copies(bBurstsAreCopies, true);
		StruckByTheBursts.Reset();
		int32 StruckInAll = 0;
		{
			TGuardValue<FVector> AtTheFeet(RiftLocation, Feet);
			StruckInAll += StrikeAsItRises();
		}
		StruckInAll += StrikeAsItRises();
		StruckAsItRose = StruckInAll;
		StruckByTheBursts.Reset();
	}
	else
	{
		StrikeAsItRises();
	}
	TGuardValue<bool> Recording(bRecordingWhatRises, bJoinedByALine);

	// AND WHEN A ROW SAYS SO, EACH RISES AT THE FEET OF THE NEXT ENEMY NEAREST THE POINT, and pins it (Shallow Graves'
	// skill enchantment, DTH-GAX-S-3, 2026-12-18). The enemies are chosen once, before anything rises, nearest the point
	// first; a minion with none left rises at the point. See `SummonRisesAtEnemiesPinSecondsStat`.
	RoseAtEnemiesLastUse.Reset();
	PinnedLastUse.Reset();
	const float PinSeconds = RisesAtEnemiesPinSeconds();
	TArray<AActor*> RiseAt;
	if (PinSeconds > 0.0f)
	{
		for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, RiftLocation, RisesAtEnemiesWithinCm))
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				RiseAt.Add(Enemy);
			}
		}
	}

	int32 Raised = 0;
	bool bNoRoom = false;
	TArray<ACataclysmMinion*> RoseThisPress;
	for (int32 Index = 0; Index < FMath::Max(1, Params.Count); ++Index)
	{
		AActor* AtTheFeetOf = RiseAt.IsValidIndex(Index) ? RiseAt[Index] : nullptr;
		bool bRose = false;
		{
			// THE POINT, FOR THIS ONE MINION ONLY: put back after, so the rest of the use still knows where it was aimed.
			// AND THE FIRST AT THE CASTER'S FEET, FOR A ROW THAT JOINS WHAT RISES BY A LINE (DTH-STF-U-4).
			const FVector Here = AtTheFeetOf ? AtTheFeetOf->GetActorLocation()
				: bJoinedByALine && Index == 0 ? Feet
											   : RiftLocation;
			TGuardValue<FVector> RisesThere(RiftLocation, Here);
			if (ACataclysmMinion* Rose = SummonOne())
			{
				bRose = true;
				RoseThisPress.Add(Rose);
			}
		}
		if (AtTheFeetOf)
		{
			// THROUGH THE ONE PIN EVERY SKILL USES, with no damage taken increase, which refuses an enemy immune to a pin,
			// one whose crowd control resistance takes the hold to nothing (Unyielding's 100) and one that cannot be
			// rooted, and shortens it by a lower resistance, as for every pin (2026-12-18). Ruled by the coordinating
			// session 2026-12-18: no exception of this row's own. Whether or not the minion found room to rise, the grave
			// opened under the enemy.
			const bool bPinned = UCataclysmSkillEffects::ApplyPin(Self, AtTheFeetOf, PinSeconds, 0.0f);
			RoseAtEnemiesLastUse.Add(AtTheFeetOf);
			PinnedLastUse.Add(bPinned);
		}
		if (bRose)
		{
			++Raised;
		}
		else
		{
			bNoRoom = !UCataclysmCommand::HasRoomToReserve(Self, FervourReserveFor(Self, Params, SkillTags, this));
		}
	}

	// AND WHAT THE NECROMANCER'S LEGION DOES AFTER A PRESS OF A PERMANENT SUMMON: Bone Lord's two more when it raised any,
	// Reforged's heal when the pool had no room. Nothing for any other row (the Death line's finishing slice B).
	UCataclysmNecromancerArmy::AfterASummon(Self, this, Raised, bNoRoom);

	// AND WHAT ROSE ON ITS WAY, WHEN A ROW SAYS SO: Barrow Guard's charge and Wailing Host's passes (DTH-GS-U-4 and
	// DTH-GS-S-5, 2026-12-19). After the burst, which went off where they rose.
	SendWhatRoseOnItsWay(RoseThisPress);

	// AND WHAT ROSE, JOINED IN THE ORDER IT ROSE, one line between each and the next (DTH-STF-U-4, ruled 2026-12-19).
	if (bJoinedByALine)
	{
		for (int32 Index = 1; Index < RoseLastUse.Num(); ++Index)
		{
			// TWO THAT ROSE AT ONE POINT ARE JOINED BY NO LINE: a line of no length catches nothing (ruled 2026-12-19).
			// Only the first two are placed by the row, at the feet and at the aim; a third and later rise where they
			// would without it, often at the aimed point beside the second.
			const ACataclysmMinion* Before = RoseLastUse[Index - 1].Get();
			const ACataclysmMinion* After = RoseLastUse[Index].Get();
			if (Before && After && FVector::Dist2D(Before->GetActorLocation(), After->GetActorLocation()) < 1.0f)
			{
				continue;
			}
			if (ACataclysmTether* Line = ACataclysmTether::Join(
					Self, RoseLastUse[Index - 1].Get(), RoseLastUse[Index].Get(), JoinedLineHalfWidthCm,
					LineCripplePercent, JoinedLineCrippleSeconds, this))
			{
				LinesLastUse.Add(Line);
			}
		}
		UE_LOG(LogCataclysm, Log, TEXT("'%s' raised %d at the caster's feet and the point, joined by %d lines."),
			   *SkillName, RoseLastUse.Num(), LinesLastUse.Num());
	}
}

const TCHAR* UCataclysmSummonSkill::SummonJoinedByALineCripplePercentStat =
	TEXT("summon_joined_by_a_line_cripple_percent");

const TCHAR* UCataclysmSummonSkill::SummonChargesFarthestWithinMetresStat =
	TEXT("summon_charges_farthest_within_metres");

const TCHAR* UCataclysmSummonSkill::SummonPassesThroughEnemiesStat = TEXT("summon_passes_through_enemies");

float UCataclysmSummonSkill::ChargesFarthestWithinCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Barrow Guard's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(SummonChargesFarthestWithinMetresStat), SkillTags, 0.0f))
			* 100.0f
				: 0.0f;
}

bool UCataclysmSummonSkill::PassesThroughEnemiesWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Wailing Host's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(SummonPassesThroughEnemiesStat), SkillTags, 0.0f) > 0.0f;
}

int32 UCataclysmSummonSkill::LayItsEffectsFromAMinionsCharge(AActor* Target) const
{
	return IsValid(Target) && !UCataclysmSkillEffects::IsDead(Target) ? ApplyNamedEffectsTo(Target) : 0;
}

void UCataclysmSummonSkill::SendWhatRoseOnItsWay(const TArray<ACataclysmMinion*>& Risen)
{
	ChargedAtLastUse.Reset();
	AActor* Self = Avatar();
	if (!Self || Risen.IsEmpty())
	{
		return;
	}

	// THE SHADES' PASSES, each at twice the walk speed it rose with (accepted 2026-12-19).
	if (PassesThroughEnemiesWithRows())
	{
		for (ACataclysmMinion* Shade : Risen)
		{
			const UCharacterMovementComponent* Walk = IsValid(Shade) ? Shade->GetCharacterMovement() : nullptr;
			if (Walk)
			{
				Shade->BeginPassesThroughEnemies(Walk->MaxWalkSpeed * 2.0f, PassBeyondCm);
			}
		}
		UE_LOG(LogCataclysm, Log, TEXT("'%s' sent %d to pass through enemies."), *SkillName, Risen.Num());
		return;
	}

	// THE GUARDS' CHARGE, AT THE FARTHEST LIVING ENEMY WITHIN REACH OF WHERE THEY ROSE.
	const float WithinCm = ChargesFarthestWithinCm();
	if (WithinCm <= 0.0f)
	{
		return;
	}
	AActor* Farthest = nullptr;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, RiftLocation, WithinCm))
	{
		if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
		{
			Farthest = Enemy;
		}
	}
	if (!Farthest)
	{
		return;
	}
	ChargedAtLastUse = Farthest;

	// SIDE BY SIDE (ruled 2026-12-19): each guard ends short of the enemy's body, the first to one side of the line
	// from where they rose and the second to the other, a third and later behind the two on the line itself.
	FVector Along = Farthest->GetActorLocation() - RiftLocation;
	Along.Z = 0.0f;
	if (!Along.Normalize())
	{
		Along = Self->GetActorForwardVector();
		Along.Z = 0.0f;
		Along = Along.GetSafeNormal();
	}
	const FVector Across(-Along.Y, Along.X, 0.0f);
	const float EnemyRadiusCm = UCataclysmTargeting::BodyRadiusOf(Farthest);
	for (int32 Index = 0; Index < Risen.Num(); ++Index)
	{
		ACataclysmMinion* Guard = Risen[Index];
		if (!IsValid(Guard))
		{
			continue;
		}
		const float GuardRadiusCm = UCataclysmTargeting::BodyRadiusOf(Guard);
		const float Side = Index == 0 ? 1.0f : Index == 1 ? -1.0f : 0.0f;
		const float Short = GuardRadiusCm + EnemyRadiusCm + SideBySideGapCm + (Index >= 2 ? 2.0f * GuardRadiusCm : 0.0f);
		const FVector End = Farthest->GetActorLocation() - Along * Short + Across * Side * (GuardRadiusCm + SideBySideGapCm);
		Guard->BeginMinionCharge(End, GuardChargeCmPerSecond, ECataclysmMinionChargeLays::TheSummonsEffects,
								 /*bThroughBodies=*/true);
	}
	UE_LOG(LogCataclysm, Log, TEXT("'%s' sent %d to charge '%s', within %.0fcm."), *SkillName, Risen.Num(),
		   *Farthest->GetName(), WithinCm);
}

float UCataclysmSummonSkill::JoinedByALineCripplePercent() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Bone Choir's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(SummonJoinedByALineCripplePercentStat), SkillTags, 0.0f))
				: 0.0f;
}

ACataclysmProjectile* UCataclysmSummonSkill::ThrowTheSummon()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		return nullptr;
	}
	const FVector From = CastOrigin();
	const FVector To = RiftLocation;

	// LOBBED, at the arc Infernal Plunge's thrown greataxe and Bolas are given, so it comes down where it was aimed
	// whatever stands between. THE SPEED IS READ ONLY FOR AN AIM AT THE CASTER'S FEET, where the shot lands at once.
	const float FlightSeconds = ACataclysmProjectile::LobFlightSecondsFor(
		UCataclysmShapeParamRows::RowLobArcHeightFraction, static_cast<float>(FVector::Dist2D(From, To)));

	// A SHOT THAT STRIKES NOTHING: no damage, nothing struck under its flight, and no blast where it stops. It is the
	// drawn flight alone; the burst where it lands is `StrikeAsItRises`, priced as minion damage. ITS RADIUS IS ONLY ITS
	// SIZE: `Fire` refuses a radius of nought, and nothing reads this one to strike. 40 cm, a judgement of the building
	// session: about an imp's size.
	ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
		Self, From, To, /*InRadiusCm=*/ThrownSummonBodyRadiusCm, /*InSpeed=*/1400.0f, /*InPierce=*/0, /*bInReturns=*/false,
		/*InDamagePercent=*/0.0f, SkillTags, /*bInBurns=*/false, /*InBodyMesh=*/nullptr, FlightSeconds,
		/*InCritChancePercent=*/-1.0f, /*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/this);
	LastThrownSummon = Shot;
	if (!Shot)
	{
		return nullptr;
	}
	Shot->bStrikesOnlyWhereItLands = true;
	Shot->bDetonatesWhenItStops = false;
	Shot->OnFinished.AddUObject(this, &UCataclysmSummonSkill::ThrownSummonLanded);
	FCataclysmSkillVisuals::BeginFlight(Self, *Shot, LooksAs(), TypeItsEffectsAreDrawnAs(), ThrownSummonBodyRadiusCm, CastingDevice() != nullptr);
	++SummonsThrown;

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' threw what it raises %.0fcm, %.2f seconds in the air."),
		   *SkillName, FVector::Dist2D(From, To), FlightSeconds);
	return Shot;
}

void UCataclysmSummonSkill::ThrownSummonLanded(ACataclysmProjectile* Shot)
{
	// AT THE PLACE IT WAS AIMED, which is where a lob comes down: `RiftLocation` was fixed when it was thrown.
	StrikeAndRaiseAtTheRift();
}

void UCataclysmSummonSkill::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	// A RIFT CUT SHORT SPAWNS NOTHING MORE AND DOES NOT COLLAPSE, BY NAME. Ruled
	// 2026-10-08. `SpawnTimer` tears the next imp out of an open rift and
	// `CollapseTimer` closes it: the collapse's blow, and the destroying of the
	// imps it made. Open the Rift is the one row that has either.
	//
	// SO THE IMPS AN INTERRUPTED RIFT ALREADY MADE ARE NOT DESTROYED, and its
	// burning ground stays for its own length. Both are already in the world,
	// which the ruling keeps; each imp still has the lifetime it was made with.
	//
	// THE ENGINE CLEARS THEM AS WELL, as `UCataclysmStrikeSkill::EndAbility`
	// says of its own, and this does not lean on that. An ordinary end is
	// `Collapse`, called by `CollapseTimer` itself after it has cleared
	// `SpawnTimer`.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpawnTimer);
		World->GetTimerManager().ClearTimer(CollapseTimer);
	}
	FCataclysmSkillVisuals::EndLasting(RiftEffects);

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility,
					  bWasCancelled);
}

const TCHAR* UCataclysmSummonSkill::SummonReleasedByYourHitsStat = TEXT("summon_released_by_your_hits");

bool UCataclysmSummonSkill::ReleasedByYourHitsWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Grave Mouth's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(SummonReleasedByYourHitsStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmSummonSkill::ReleaseAtTheStruck(AActor* Struck)
{
	if (!bReleasedByHitsThisUse || !IsValid(Struck))
	{
		return;
	}
	// THE SAME TOTAL THE TIMER STOPS AT (`SpawnTick`): the row's `MaxActive` made by this use, "up to 8", which is the
	// skill's own "8 in all".
	const int32 Cap = Params.MaxActive;
	if (Cap > 0 && Minions.Num() >= Cap)
	{
		return;
	}
	// AT THE FEET OF THE ENEMY STRUCK, for this one minion only, as Shallow Graves raises its husks (`RisesThere`).
	TGuardValue<FVector> RisesThere(RiftLocation, Struck->GetActorLocation());
	SummonOne();
}

void UCataclysmSummonSkill::SpawnTick()
{
	// "Spawns a lesser imp every 2 seconds to a maximum of 5." The maximum is a
	// total for this rift rather than a rolling cap, so once it has made five it
	// stops rather than replacing them. THE ROW'S OWN FIGURE: a total made by one
	// cast is not the count cap issue #2787 removed, and no bonus raises it.
	const int32 TickCap = Params.MaxActive;
	if (TickCap > 0 && Minions.Num() >= TickCap)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(SpawnTimer);
		}
		return;
	}
	SummonOne();
}

void UCataclysmSummonSkill::Collapse()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpawnTimer);
	}

	AActor* Self = Avatar();
	BurstAtCollapse = 0;
	DrawItsOwnEffects(ECataclysmVisualMoment::Finish, RiftLocation, RiftLocation);

	// "When the rift closes it collapses, dealing 400% weapon damage in its
	// radius and destroying the imps it spawned."
	if (Self && Params.FinalHitPercent > 0.0f && ScaledRadiusCm() > 0.0f)
	{
		const FVector ClosesAt = GatherBeforeTheStrike(RiftLocation);
		const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, ClosesAt, ScaledRadiusCm());

		// THE COLLAPSE COMES AFTER THE CAST, so Chorus does not repeat it.
		TGuardValue<bool> AfterTheCast(bHitsAfterTheCast, true);
		FCataclysmAreaStrike Collapsing(*this, AreaFor(ClosesAt, ScaledRadiusCm()), Params.FinalHitPercent);
		HitTargets(Caught, Params.FinalHitPercent);
		TArray<AActor*> Landed;
		for (AActor* Each : Caught)
		{
			if (IsValid(Each) && BlowLandedOn(Each))
			{
				Landed.Add(Each);
			}
		}
		DrawOnTheStruck(Landed, ClosesAt);
	}

	// AND WHAT THE RIFT MADE BURSTS, WHEN THE ROW SAYS SO, BEFORE WHAT IS LEFT IS DESTROYED. Issue #2885, the Death
	// draft's N12, slice DS4: the Staff's Grave Mouth, "when the grave closes, every wisp still out bursts at once".
	// Each living one explodes as `ACataclysmMinion::Explode` explodes, for its own blow in the row's radius, which
	// destroys it and frees its reserve; a minion already dead bursts nothing and is destroyed below with the rest.
	//
	// GATHERED FIRST AND BURST AFTER, as `UCataclysmSkillTemplate::DetonateOwnMinionsWhere` gathers: a burst strikes
	// enemies, and a kill it makes may raise a minion into this skill's list (`SpawnOneAtAKill`), so the list is read
	// once, before the first goes off, and each is asked again as it comes up.
	if (Params.bCollapseBursts)
	{
		TArray<TWeakObjectPtr<ACataclysmMinion>> StillOut;
		for (const TObjectPtr<ACataclysmMinion>& Made : Minions)
		{
			if (IsValid(Made) && !UCataclysmSkillEffects::IsDead(Made))
			{
				StillOut.Add(Made.Get());
			}
		}
		// ONE GROUP, since the shotgun stat (ruled 2026-12-05): every wisp bursts at once, so an enemy in reach of several
		// bursts is struck by the first (`ACataclysmMinion::ExplodeAsOneOf`). A skill that can shotgun makes no record,
		// and every burst strikes every enemy in its reach, as before.
		const TSharedPtr<FCataclysmStruckOnce> AllAtOnce = NewGroupRecord();
		for (const TWeakObjectPtr<ACataclysmMinion>& One : StillOut)
		{
			ACataclysmMinion* Bursting = One.Get();
			if (IsValid(Bursting) && !UCataclysmSkillEffects::IsDead(Bursting))
			{
				Bursting->ExplodeAsOneOf(AllAtOnce.Get());
				++BurstAtCollapse;
			}
		}
		UE_LOG(LogCataclysm, Verbose, TEXT("'%s' closed and %d of what it raised burst."), *SkillName, BurstAtCollapse);
	}

	for (const TObjectPtr<ACataclysmMinion>& Minion : Minions)
	{
		if (IsValid(Minion))
		{
			Minion->Destroy();
		}
	}
	Minions.Reset();
	// AND THE CASTER'S HITS LET NOTHING MORE OUT (Grave Mouth, DTH-STF-S-6): the use has closed.
	bReleasedByHitsThisUse = false;

	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

// ==========================================================================
// Aura -- Conflagration, Living Pyre
// ==========================================================================

UCataclysmAuraSkill::UCataclysmAuraSkill()
{
	// LEFT FALSE DELIBERATELY. Allowing a retrigger makes the engine end the
	// running instance and start it again, which for a toggle means a second
	// press restarts the aura instead of stopping it. The stop belongs in
	// InputPressed; see the comment on it.
	bRetriggerInstancedAbility = false;
}

void UCataclysmAuraSkill::InputPressed(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	// Issue #36 requires the aura to toggle. The aura slot has no cooldown --
	// there is nothing to wait for on a toggle -- so this is the only thing
	// stopping the key from being pressed to no effect while it runs.
	//
	// AND IT NEEDS A RELEASE FIRST, WHICH IS THE WHOLE OF ISSUE #1114. The press
	// this reacts to arrives EVERY FRAME the key is held, because
	// `ACataclysmPlayerController::Input_AbilitySlotPressed` is bound to
	// `ETriggerEvent::Triggered`. Without waiting for a release, holding the key
	// switched the aura off on one frame and
	// `UCataclysmAbilitySystemComponent::ProcessAbilityInput` started it again
	// on the next, and every start paid a full health cost. One press by the
	// project owner on 2026-08-31 charged five costs of about 253 health inside
	// 117 milliseconds and killed them.
	//
	// EVERY OTHER SLOT WAS SAFE FROM THIS BECAUSE IT HAS A COOLDOWN. Holding a
	// key on those repeats the cast, which issue #1016's comment says is wanted,
	// and the cooldown decides how often. The aura is the only slot with none.
	if (bHeld && bKeyReleasedSinceActivation)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo,
				   /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
	}
}

void UCataclysmAuraSkill::InputReleased(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	// THE RELEASE ENDS NOTHING, AND ARMS THE SWITCH-OFF. A toggle stays on when
	// the key comes up; that is what makes it a toggle rather than a hold. What
	// the release changes is that the NEXT press is a new press rather than
	// another frame of the one that started the aura.
	bKeyReleasedSinceActivation = true;
}

void UCataclysmAuraSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	AActor* Self = Avatar();
	UWorld* World = Self ? Self->GetWorld() : nullptr;
	if (!World)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	bHeld = true;
	BeganAtSeconds = World->GetTimeSeconds();
	bEndedForLackOfMana = false;
	Pulses = 0;

	// SET ON AN ENEMY WHEN A ROW SAYS SO AND ONE IS IN REACH (Living Pyre's skill enchantment, DEM-FST-U-4,
	// 2026-12-14). See `AuraSetOnEnemyWithinMetresStat`.
	bSetOnAnEnemy = false;
	Host.Reset();
	SetOnTheAimedEnemy();

	// AND AROUND THE NEAREST PERMANENT MINION WHEN A ROW SAYS SO (Pall of Ending's skill enchantment, DTH-ALL-A-4,
	// 2026-12-19), chosen now and again whenever it stands around none. See `AuraStandsAroundPermanentMinionStat`.
	MinionHost.Reset();
	RingCentre();

	// THE PYRE STARTS COLD EVERY TIME IT IS LIT. Living Pyre's "every hit you
	// take raises the pyre's fire damage" is a count for this use of the skill,
	// not a tally the character carries between casts, and the ability instance
	// is per actor and outlives the activation -- so a second cast would
	// otherwise begin at whatever the first one ended at. Issue #1162.
	BlowsTaken = 0;
	HealthReturned = 0.0f;
	BurnsPassedOn = 0;
	TimesFed = 0;
	TimesFedByWounds = 0;

	// A BURNING ENEMY THAT DIES IN THE RING PASSES ITS BURN ON, for a row stating it: Demonic's Conflagration, the
	// owner's ruling of 2026-11-25 ("Go with A"). Bound while the aura runs and removed in `EndAbility`. AND A DEATH IN
	// THE RING FEEDS THE CASTER, for the Void's Feeding Dark (the owner's choice of 2026-12-21).
	// AND MORE ARMS GROW WHERE ONE DIES, for a row of Grasping Dark's (2026-12-23).
	EndWhatGrew();
	if (Params.BurnPassesOnDeath > 0.0f || Params.DeathHealthPercent > 0.0f
		|| FromWornRows(AuraGrowsWhereEnemiesDieWithinMetresStat) > 0.0f)
	{
		if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World))
		{
			Events->OnDeath.Remove(SomeoneDiedHandle);
			SomeoneDiedHandle = Events->OnDeath.AddUObject(this, &UCataclysmAuraSkill::OnSomeoneDied);
		}
	}

	// AND THE KEY COUNTS AS STILL DOWN UNTIL A RELEASE ARRIVES. Issue #1114.
	// Cleared here rather than in `EndAbility`, because the aura also ends for
	// reasons that are not a key press -- no longer fitting its holder's mana, or
	// a duration expiring -- and a fresh activation is the only moment at which
	// "the key has not been let go yet" is true again.
	bKeyReleasedSinceActivation = false;

	// AND A TOGGLED AURA HOLDS ITS RESERVATION FROM NOW UNTIL IT ENDS, ruled 2026-11-27 under the owner's choice
	// "Reserve, don't drain". `CheckCost` has already found the room. NOT FIXED: the holder's ability system asks it
	// again whenever the skill levels or the stat line moves, and every second, so it follows the holder's maximum mana
	// too (`RepriceAuraReservations`), ruled 2026-11-27, "reprice auras LIVE, as Fervour reserves are". Out of health,
	// the same percentage of the maximum, for a character whose mana pool became health (Water to Blood).
	bTookAReservation = false;
	DrawItsOwnEffects(ECataclysmVisualMoment::Cast, Self->GetActorLocation(), Self->GetActorLocation(), Self);
	// A ROW THAT MAKES A TIMED AURA ONE CALL (Grave Muster, DTH-GS-P-6) CALLS ONCE AND ENDS: no reservation, no pulse
	// and no finish timer. Only a timed aura, which reserves nothing, so nothing taken above needs giving back.
	if (Params.Duration > 0.0f && BecomesOneCallWithRows())
	{
		CarryTheCall();
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// AND A BOSS ALREADY INSIDE IS LOOKED AT NOW, so what it loses before the first pulse counts and what it had lost
	// before the aura was switched on does not.
	BossesInside.Reset();
	NoteWhatBossesLost(EnemiesInsideAnyRing());

	if (Reserves(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr))
	{
		if (UCataclysmAbilitySystemComponent* Reserving = Cast<UCataclysmAbilitySystemComponent>(
				ActorInfo->AbilitySystemComponent.Get()))
		{
			Reserving->HoldAuraReservation(this, Handle, ManaReservationFor(Reserving),
										   ManaPoolBecomesHealth(Reserving));
			bTookAReservation = true;
		}
	}

	PulsesMade = 0;
	const float Period = SecondsBetweenPulses();
	World->GetTimerManager().SetTimer(
		PulseTimer, this, &UCataclysmAuraSkill::PulseTick,
		Period, /*bLoop=*/true, /*InFirstDelay=*/Period);

	// AND A ROW THAT STRIKES THE MOST ARMOURED ENEMY INSIDE DOES SO EVERY 2 SECONDS, counted from now (Blood and Iron's
	// skill enchantment, WAR-ALL-A-2, 2026-12-19). See `AuraStrikesMostArmouredPercentStat`.
	MostArmouredStrikes = 0;
	LastMostArmouredStruck.Reset();
	if (StrikesMostArmouredPercentWithRows() > 0.0f)
	{
		World->GetTimerManager().SetTimer(
			MostArmouredTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { StrikeTheMostArmoured(); }),
			MostArmouredStrikeEverySeconds, /*bLoop=*/true, /*InFirstDelay=*/MostArmouredStrikeEverySeconds);
	}

	// Living Pyre is an Ultimate lasting 6 seconds. Conflagration has no
	// duration and is held until it is switched off, or let go because it no longer fits.
	if (Params.Duration > 0.0f)
	{
		World->GetTimerManager().SetTimer(
			FinishTimer, this, &UCataclysmAuraSkill::Finish,
			Params.Duration, /*bLoop=*/false);
	}
	DrawItsRings();
	DrawWhoIsInside();
}

void UCataclysmAuraSkill::NoteSetAlight(AActor& Enemy)
{
	const UWorld* const World = GetWorld();
	if (!World || !FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Cursed))
	{
		return;
	}
	// AS LONG AS THIS BURN ALONE LASTS on that enemy, as `ApplyDamageOverTime` works it out from the user's stats and the enemy's.
	FGameplayTagContainer Asked(SkillTags);
	Asked.AddTag(UCataclysmSkillEffects::BurnTag());
	FGameplayTagContainer Laid(UCataclysmSkillEffects::BurnTag());
	Laid.AddTag(UCataclysmDamageCalculation::DamageOverTimeTag());
	const float Seconds = UCataclysmSkillEffects::DamageOverTimeNumbers(
		UCataclysmTargeting::AbilitySystemOf(Avatar()), /*DamagePerTick=*/1.0f, UCataclysmSkillEffects::BurnNumbers().DurationSeconds, Asked).DurationSeconds;
	OwnFireUntil.Add(&Enemy, World->GetTimeSeconds() + UCataclysmDebuffs::DurationOn(UCataclysmTargeting::AbilitySystemOf(&Enemy), Seconds, Laid));
}

void UCataclysmAuraSkill::DrawWhoIsInside()
{
	AActor* const Self = Avatar();
	if (!bHeld || !Self || !DrawsItsOwnEffects())
	{
		return;
	}
	const FName Type = TypeItsEffectsAreDrawnAs();
	const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = OwnFireUntil.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || It.Value() <= Now)
		{
			It.RemoveCurrent();
		}
	}
	const auto ShowOnThem = [&](TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UObject>>>& Shown, ECataclysmVisualMoment Moment,
								const TArray<FGameplayTag>& Laid, bool bOnlyItsOwnFire)
	{
		// FOR AS LONG AS IT CARRIES WHAT THE AURA LAYS, outside as well and after the aura is over, and for as long as it is inside one that
		// lays nothing. An enemy that wears it gets no second one, and one it could not be laid on gets none.
		TArray<AActor*> Inside = EnemiesInsideAnyRing();
		const auto Carries = [&](AActor* One)
		{
			return (!bOnlyItsOwnFire || OwnFireUntil.Contains(One)) && Laid.ContainsByPredicate([One](const FGameplayTag& Each) { return UCataclysmSkillEffects::HasTag(One, Each); });
		};
		EndOnWhoeverLeft(Shown, [&](AActor* One) { return Laid.IsEmpty() ? Inside.Contains(One) : Carries(One); });
		if (bOnlyItsOwnFire)
		{
			// SET ALIGHT AGAIN, IT GOES ON, and is not begun anew.
			for (const auto& One : Shown)
			{
				FCataclysmSkillVisuals::KeepFor(One.Value, static_cast<float>(OwnFireUntil.FindRef(One.Key) - Now));
			}
		}
		const FVector Centre = PulseCentre();
		Inside.StableSort([&Centre](const AActor& One, const AActor& Other)
		{
			return FVector::DistSquared2D(One.GetActorLocation(), Centre) < FVector::DistSquared2D(Other.GetActorLocation(), Centre);
		});
		for (AActor* const One : Inside)
		{
			if (Shown.Num() >= CataclysmSkillVisualRows::StruckAtOnce)
			{
				break;
			}
			if (!IsValid(One) || UCataclysmSkillEffects::IsDead(One) || Shown.Contains(One) || (!Laid.IsEmpty() && !Carries(One)))
			{
				continue;
			}
			if (Laid.IsEmpty())
			{
				Shown.Add(One, FCataclysmSkillVisuals::BeginLasting(One, LooksAs(), Type, Moment));
			}
			else
			{
				// THIS ONE ENDS BY ITSELF with what it carries, after the aura as well (`EndItsRings`).
				Shown.Add(One, FCataclysmSkillVisuals::BeginWound(*Self, *One, LooksAs(), Type, One->GetActorLocation(), Laid, Moment,
																  bOnlyItsOwnFire ? static_cast<float>(OwnFireUntil.FindRef(One) - Now) : 0.0f));
			}
		}
	};
	// A SIGN ENDS WITH ITS OWN CONDITION AND NO OTHER: an aura that shows both an effect and an ailment (Grasping Dark: arms round the feet
	// of a crippled enemy, shards in a splintered one) keeps each by its own. One with a single look keeps that by whatever it lays.
	const TArray<FGameplayTag> Named = NamedEffectTags();
	TArray<FGameplayTag> OfTheAilment = WhatItsBlowsLeave();
	OfTheAilment.RemoveAll([&Named](const FGameplayTag& One) { return Named.Contains(One); });
	const bool bShowsTheAilment = !OfTheAilment.IsEmpty() && FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Wound);
	if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Cursed))
	{
		// AND THE FIRE OF AN AURA THAT SETS ALIGHT IS THAT SKILL'S OWN (Conflagration's flames at the feet): it goes with the aura's own burn,
		// though somebody else's burn or the aura's Shred stands on.
		const bool bNamedOnly = bShowsTheAilment && !Named.IsEmpty();
		const bool bOwnFire = Params.bBurns && !bNamedOnly;
		ShowOnThem(ShownOnEnemies, ECataclysmVisualMoment::Cursed,
				   bNamedOnly ? Named : bOwnFire ? TArray<FGameplayTag>{UCataclysmSkillEffects::BurnTag()} : WhatItsBlowsLeave(), bOwnFire);
	}
	if (bShowsTheAilment)
	{
		ShowOnThem(WoundsOnEnemies, ECataclysmVisualMoment::Wound, OfTheAilment, /*bOnlyItsOwnFire=*/false);
	}
	if (FCataclysmSkillVisuals::HasFor(LooksAs(), ECataclysmVisualMoment::Sheltered))
	{
		// WHOM IT HELPS (`HelpAlliesInside`): the user while it stands inside, and every ally inside that takes help from allies.
		const FVector Centre = RingCentre();
		TArray<AActor*> Inside;
		if (FVector::Dist2D(Self->GetActorLocation(), Centre) <= ScaledRadiusCm())
		{
			Inside.Add(Self);
		}
		for (AActor* const Ally : UCataclysmTargeting::FindAlliesInSphere(GetWorld(), Self, Centre, ScaledRadiusCm()))
		{
			if (IsValid(Ally) && !UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies(Ally))
			{
				Inside.AddUnique(Ally);
			}
		}
		EndOnWhoeverLeft(ShownOnItsSide, [&](AActor* One) { return Inside.Contains(One); });
		for (AActor* const One : Inside)
		{
			if (ShownOnItsSide.Num() >= CataclysmSkillVisualRows::StruckAtOnce)
			{
				break;
			}
			if (!ShownOnItsSide.Contains(One) && !UCataclysmSkillEffects::IsDead(One))
			{
				ShownOnItsSide.Add(One, FCataclysmSkillVisuals::BeginLasting(One, LooksAs(), Type, ECataclysmVisualMoment::Sheltered));
			}
		}
	}
}

void UCataclysmAuraSkill::DrawItsRings()
{
	AActor* const Self = Avatar();
	if (!bHeld || !Self || !DrawsItsOwnEffects())
	{
		return;
	}
	// ROUND WHOEVER `PulseCentre` STANDS IT ROUND, and round nobody but at a place once the enemy it was set on has died.
	const FVector Centre = PulseCentre();
	AActor* const OnTheEnemy = Host.Get();
	AActor* const Carrier = !bSetOnAnEnemy ? (MinionHost.IsValid() ? MinionHost.Get() : Self)
		: OnTheEnemy && !UCataclysmSkillEffects::IsDead(OnTheEnemy) ? OnTheEnemy : nullptr;
	// AS MANY AS ARE SEEN AT ONCE, the carrier's own first and then who has one: one more would end the oldest, which would begin again at the next
	// pulse and end another.
	const int32 Most = FCataclysmSkillVisuals::MostAtOnce(LooksAs(), ECataclysmVisualMoment::While);
	TArray<AActor*> Carriers;
	if (Carrier)
	{
		Carriers.Add(Carrier);
	}
	const TArray<AActor*> Followers = FollowersWithARing();
	for (const bool bHasOne : {true, false})
	{
		for (AActor* const Follower : Followers)
		{
			if (Carriers.Num() < Most && RingsDrawn.Contains(Follower) == bHasOne)
			{
				Carriers.AddUnique(Follower);
			}
		}
	}
	// WHAT IS NOT SEEN ANY MORE IS NOT KEPT AS DRAWN: another skill's or another player's may have ended it.
	for (auto It = RingsDrawn.CreateIterator(); It; ++It)
	{
		if (!Carriers.Contains(It.Key().Get()) || !FCataclysmSkillVisuals::IsAnySeen(It.Value()))
		{
			FCataclysmSkillVisuals::EndLasting(It.Value());
			It.RemoveCurrent();
		}
	}
	// AS WIDE AS THE PULSE REACHES NOW: what the user wears may have changed since a ring began.
	const float ReachesCm = ScaledRadiusCm();
	if (RingsDrawnCm > 0.0f && ReachesCm > 0.0f && FMath::Abs(ReachesCm - RingsDrawnCm) > 5.0f)
	{
		for (const auto& One : RingsDrawn)
		{
			FCataclysmSkillVisuals::Resize(One.Value, ReachesCm / RingsDrawnCm);
		}
		FCataclysmSkillVisuals::Resize(RingAtAPlace, ReachesCm / RingsDrawnCm);
		RingsDrawnCm = ReachesCm;
	}
	else if (RingsDrawn.IsEmpty() && RingAtAPlace.IsEmpty())
	{
		RingsDrawnCm = ReachesCm;
	}
	for (AActor* const One : Carriers)
	{
		if (!RingsDrawn.Contains(One))
		{
			TArray<TWeakObjectPtr<UObject>> Began = FCataclysmSkillVisuals::BeginLasting(
				One, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::While, nullptr, NAME_None, FVector::ZeroVector, RingsDrawnCm);
			if (FCataclysmSkillVisuals::IsAnySeen(Began))
			{
				RingsDrawn.Add(One, MoveTemp(Began));
			}
		}
	}
	if (!Carrier && (RingAtAPlace.IsEmpty() || !FCataclysmSkillVisuals::IsAnySeen(RingAtAPlace)))
	{
		RingAtAPlace = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::While,
															 Centre, RingsDrawnCm);
	}
	ShowWhereItGrew();
	ShowHowHotItIs();
}

void UCataclysmAuraSkill::ShowWhereItGrew()
{
	const AActor* const Self = Avatar();
	const float ReachesCm = AreaFromWornRowsCm(AuraGrowsWhereEnemiesDieWithinMetresStat);
	if (!Self || GrownAt.IsEmpty())
	{
		return;
	}
	if (ReachesCm <= 0.0f)
	{
		// THE ROW IS NOT WORN ANY MORE, and nothing is reached there until it is again.
		for (TArray<TWeakObjectPtr<UObject>>& One : ShownWhereItGrew)
		{
			FCataclysmSkillVisuals::EndLasting(One);
		}
		return;
	}
	// AS WIDE AS THEY REACH NOW, as the rings are.
	if (GrownDrawnCm > 0.0f && FMath::Abs(ReachesCm - GrownDrawnCm) > 5.0f)
	{
		for (const TArray<TWeakObjectPtr<UObject>>& One : ShownWhereItGrew)
		{
			FCataclysmSkillVisuals::Resize(One, ReachesCm / GrownDrawnCm);
		}
		GrownDrawnCm = ReachesCm;
	}
	else if (GrownDrawnCm <= 0.0f)
	{
		GrownDrawnCm = ReachesCm;
	}
	ShownWhereItGrew.SetNum(GrownAt.Num());
	for (int32 Place = 0; Place < GrownAt.Num(); ++Place)
	{
		TArray<TWeakObjectPtr<UObject>>& Its = ShownWhereItGrew[Place];
		if (Its.IsEmpty() || !FCataclysmSkillVisuals::IsAnySeen(Its))
		{
			Its = FCataclysmSkillVisuals::BeginStanding(*Self, LooksAs(), TypeItsEffectsAreDrawnAs(), ECataclysmVisualMoment::HoldsAPlace,
														GrownAt[Place], GrownDrawnCm);
		}
	}
}

void UCataclysmAuraSkill::EndWhatGrew()
{
	GrownAt.Reset();
	for (TArray<TWeakObjectPtr<UObject>>& One : ShownWhereItGrew)
	{
		FCataclysmSkillVisuals::EndLasting(One);
	}
	ShownWhereItGrew.Reset();
	GrownDrawnCm = 0.0f;
}

void UCataclysmAuraSkill::ShowHowHotItIs() const
{
	if (!UCataclysmShapeParamRows::ListWords(Params.ScalingSource).Contains(TEXT("HitTaken")))
	{
		return;
	}
	const float Hot = FCataclysmSkillVisuals::StrengthOfACount(BlowsTaken, /*Half=*/8);
	for (const auto& One : RingsDrawn)
	{
		FCataclysmSkillVisuals::SetStrength(One.Value, Hot);
	}
	if (!RingAtAPlace.IsEmpty())
	{
		FCataclysmSkillVisuals::SetStrength(RingAtAPlace, Hot);
	}
}

void UCataclysmAuraSkill::EndItsRings()
{
	for (auto& One : RingsDrawn)
	{
		FCataclysmSkillVisuals::EndLasting(One.Value);
	}
	RingsDrawn.Reset();
	FCataclysmSkillVisuals::EndLasting(RingAtAPlace);
	const auto Nobody = [](AActor*) { return false; };
	if (WhatItsBlowsLeave().IsEmpty())
	{
		EndOnWhoeverLeft(ShownOnEnemies, Nobody);
	}
	ShownOnEnemies.Reset();
	WoundsOnEnemies.Reset();
	EndOnWhoeverLeft(ShownOnItsSide, Nobody);
}

bool UCataclysmAuraSkill::StrikesFromBehindAsItBegins(const AActor* Attacker)
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Attacker));
	const UWorld* World = Attacker ? Attacker->GetWorld() : nullptr;
	if (!Mine || !World)
	{
		return false;
	}
	// EVERY RUNNING AURA, ASKED AFRESH, as `UCataclysmSelfBuffSkill::StrikesFromBehindAfterMoving` asks every running self
	// buff: there is nothing to clear when one ends.
	for (const FGameplayAbilitySpec& Spec : Mine->GetActivatableAbilities())
	{
		const UCataclysmAuraSkill* Aura = Spec.IsActive() ? Cast<UCataclysmAuraSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Aura && Aura->bHeld && Aura->Params.RearHitsSeconds > 0.0f
			&& World->GetTimeSeconds() - Aura->BeganAtSeconds <= Aura->Params.RearHitsSeconds)
		{
			return true;
		}
	}
	return false;
}

bool UCataclysmAuraSkill::Reserves(const UAbilitySystemComponent* AbilitySystem) const
{
	// A TOGGLE ONLY. A timed aura -- Living Pyre, an Ultimate of 6 seconds -- pays its slot's cost once and holds
	// nothing, as it paid once and drained nothing before 2026-11-27; its slot reserves nought anyway.
	//
	// THE DURATION THE HOLDER'S ROWS GIVE IT NOW (issue #3098), not `Params`, because `CheckCost` and the skill bar ask
	// this before a use rebuilds `Params`; all three callers get the one answer. A row only changes a duration the
	// skill states above nought, so a toggle stays a toggle.
	const FCataclysmSkillShapeParams Now = UCataclysmShapeParamRows::ParamsFor(
		StampedParamsOf(), Shape(), SkillTags, Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem));
	return Now.Duration <= 0.0f && ManaReservationFor(AbilitySystem) > 0.0f;
}

bool UCataclysmAuraSkill::OnlySwitchesOn() const
{
	// A ROW ONLY CHANGES A DURATION THE SKILL STATES ABOVE NOUGHT, so the stated one answers. AN AURA WITH A COOLDOWN OR A
	// PRICE OF ITS OWN IS USED, whatever it reserves. NOT `Reserves`: an aura whose slot reserves nothing is switched on too.
	return Params.Duration <= 0.0f && GetBaseCooldown() <= 0.0f && ManaCostOverride <= 0.0f && FervourCostOverride <= 0.0f
		&& Params.HealthCostPercent <= 0.0f;
}

float UCataclysmAuraSkill::ReservedNow() const
{
	const UCataclysmAbilitySystemComponent* Reserving = Cast<UCataclysmAbilitySystemComponent>(
		CurrentActorInfo ? CurrentActorInfo->AbilitySystemComponent.Get() : nullptr);
	return Reserving ? Reserving->AuraReservationOf(this) : 0.0f;
}

bool UCataclysmAuraSkill::HasRoomToReserve(const UAbilitySystemComponent* AbilitySystem) const
{
	const UCataclysmAbilitySystemComponent* Reserving = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Reserving)
	{
		return false;
	}
	const float Reservation = ManaReservationFor(Reserving);

	// AGAINST THE MAXIMUM LESS WHAT IS ALREADY RESERVED, NOT AGAINST THE POOL, as a Fervour reserve is measured
	// (`UCataclysmCommand::HasRoomToReserve`): a reservation is a standing claim, so mana spent does not refuse one.
	// HEALTH KEEPS A POINT, strictly more, as a cost paid from health does (`PoolCovers`).
	// MANA MAY BE RESERVED WHOLE, which four auras at 25% each come to, so the comparison allows the rounding
	// `ReleaseAurasThatNoLongerFit` allows.
	return ManaPoolBecomesHealth(Reserving)
		? Reserving->UnreservedMaximumHealth() > Reservation
		: Reserving->UnreservedMaximumMana() + KINDA_SMALL_NUMBER >= Reservation;
}

bool UCataclysmAuraSkill::CheckCost(const FGameplayAbilitySpecHandle Handle,
									const FGameplayAbilityActorInfo* ActorInfo,
									FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}
	// AND ROOM FOR THE RESERVATION, for a toggle that reserves anything. Ruled 2026-11-27. An aura already on holds its
	// own and is not asked again: its key's next press switches it off.
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (bHeld || !Reserves(AbilitySystem))
	{
		return true;
	}
	return HasRoomToReserve(AbilitySystem);
}

const TCHAR* UCataclysmAuraSkill::AuraEffectStat = TEXT("aura_effect");

float UCataclysmAuraSkill::MoreEffective(float Figure) const
{
	if (Figure <= 0.0f)
	{
		return Figure;
	}

	// THE FIGURE IS WHAT THE ROWS APPLY TO, as
	// `UCataclysmRegeneration::HealingSkillAmount` hands its stat the amount it
	// was offered. So the stat needs no base, and a holder with no row is handed
	// its figure back.
	//
	// WITH THIS SKILL'S TAGS, so a row scoped to a tag would reach only the
	// auras that carry it. The ruled row carries none and reaches every aura.
	const UCataclysmAbilitySystemComponent* Asking =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Avatar()));
	if (!Asking)
	{
		return Figure;
	}
	return FMath::Max(0.0f, Asking->StatAppliedTo(FName(AuraEffectStat), SkillTags, Figure));
}

int32 UCataclysmAuraSkill::Pulse()
{
	AActor* Self = Avatar();
	if (!Self)
	{
		Finish();
		return 0;
	}

	// NO UPKEEP SINCE 2026-11-27, ruled under the owner's choice "Reserve, don't drain": a toggled aura holds part of
	// maximum mana from the moment it is switched on (`ActivateAbility`), and a pulse takes nothing. Until then this
	// charged 20 mana a second here and switched the aura off when it could not be paid (issues #36, #1815, #1901).

	// A ring around the caster, following them. An aura's damage is a figure
	// PER SECOND, which the Skill Slots sheet says explicitly, so a pulse is
	// worth that much of a second.
	//
	// THE FIGURE IS THE ROW'S OWN AND NOUGHT WHEN IT STATES NONE, ruled
	// 2026-11-24 (issue #2875): Conflagration states 10% a second (#2869), and
	// an aura whose sentence names no damage deals none. Such a pulse is still
	// dealt, at nought, because the burn, the ailment, the shove and the pull a
	// row states ride a landed blow in `HitTargets`, whether or not it hurt.
	//
	// AROUND THE CASTER, OR AROUND THE ENEMY THE AURA IS SET ON (DEM-FST-U-4, 2026-12-14): `PulseCentre`.
	const TArray<AActor*> Inside = UCataclysmTargeting::FindEnemiesInSphere(
		GetWorld(), Self, PulseCentre(), ScaledRadiusCm());

	// SCALED BY WHATEVER THE ROW SAYS RAISES IT, WHICH IS ONE ROW. The Fist's
	// Living Pyre: "every hit you take raises the pyre's fire damage by 8% with
	// no cap", written as `MoreDamagePer=8; ScalingSource=HitTaken`. Issue
	// #1162.
	//
	// `ScaledDamagePercent(0)` IS `GetDamagePercent()`, so an aura naming no
	// scaling source deals exactly what it dealt before this line changed, which
	// is every other aura in the sheet.
	//
	// NO CEILING BINDS UNLESS THE ROW STATES ONE, and Living Pyre states none
	// because its own sentence says "with no cap".
	//
	// AND A ROW MAY MAKE THE AURA MORE EFFECTIVE. Ruled 2026-10-13: "Your auras
	// are 20%-50% more effective". TWO OF ITS FIVE FIGURES ARE HERE.
	//
	// THE GROWTH FOR A HIT TAKEN. The hits counted are multiplied before the
	// growth is worked out, so 8% a hit with 50% more is 12% a hit. `HitTaken`
	// ONLY: growth a row counts by anything else is not one of the five.
	//
	// AND THE PULSE'S DAMAGE, multiplied last, AFTER any ceiling the row states.
	// The ceiling is on what the row's own growth may reach, and this is a More
	// line of the holder's, which multiplies what the skill is worth as every
	// other More line of its does.
	const float Period = Params.Interval > 0.0f ? Params.Interval : 1.0f;
	const float Units =
		ScalingUnits(/*ConsumedCount=*/0, /*bThisTargetConsumed=*/false);
	const bool bGrowsByHitsTaken =
		UCataclysmShapeParamRows::ListHolds(Params.ScalingSource, TEXT("HitTaken"));
	const float Percent = MoreEffective(
		ScaledDamagePercent(bGrowsByHitsTaken ? MoreEffective(Units) : Units));
	{
		// A PULSE COMES AFTER THE CAST, so Chorus does not repeat it.
		TGuardValue<bool> AfterTheCast(bHitsAfterTheCast, true);
		// AND IT IS NOT A HIT ITS OWN HOST TAKES FOR THE COUNT: a pyre set on an enemy would otherwise grow 8% with
		// every pulse it struck that enemy with (DEM-FST-U-4, ruled 2026-12-17). See `NoteBlowTakenByItsHost`.
		TGuardValue<bool> OwnPulse(bInItsOwnPulse, true);
		HitTargets(Inside, Percent * Period);
	}

	// AND A RING AROUND EVERY FOLLOWER, for Hive Mind (the owner's Ritualist tree edit of 2026-12-20; see
	// `MinionsReplicateYourAurasStat`): each strikes what stands in it, at the same figure, moving nothing. `Struck` is
	// every enemy inside any ring, for the effects and shares below, which are laid once.
	TArray<AActor*> Struck = Inside;
	ReplicatedRingsLastPulse = 0;
	for (AActor* Follower : FollowersWithARing())
	{
		const TArray<AActor*> InsideItsRing = UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Self, Follower->GetActorLocation(), ScaledRadiusCm());
		{
			TGuardValue<bool> AfterTheCast(bHitsAfterTheCast, true);
			TGuardValue<bool> OwnPulse(bInItsOwnPulse, true);
			TGuardValue<bool> Still(bDisplacesNothing, true);
			HitTargets(InsideItsRing, Percent * Period);
		}
		for (AActor* Enemy : InsideItsRing)
		{
			Struck.AddUnique(Enemy);
		}
		++ReplicatedRingsLastPulse;
	}

	// AND WHERE MORE ARMS HAVE GROWN, each enemy the aura has not reached this pulse (Grasping Dark, 2026-12-23), moving nothing.
	// A COPY: the pulse may kill, and a death may grow one more.
	const float GrownCm = AreaFromWornRowsCm(AuraGrowsWhereEnemiesDieWithinMetresStat);
	const TArray<FVector> Grown = GrownAt;
	for (const FVector& Place : Grown)
	{
		TArray<AActor*> InsideIt = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Place, GrownCm);
		InsideIt.RemoveAll([&Struck](const AActor* Each) { return Struck.Contains(Each); });
		{
			TGuardValue<bool> AfterTheCast(bHitsAfterTheCast, true);
			TGuardValue<bool> OwnPulse(bInItsOwnPulse, true);
			TGuardValue<bool> Still(bDisplacesNothing, true);
			HitTargets(InsideIt, Percent * Period);
		}
		Struck.Append(InsideIt);
	}

	// AND THE EFFECT THE ROW NAMES GOES ON WHAT IS STANDING IN THE RING.
	// Conflagration: "enemies within it are continuously set alight AND have
	// their Demonic resistance reduced by 15%." The second half of that sentence
	// had no parameter until 2026-09-02 and the aura applied no named effect at
	// all. Issue #1182.
	//
	// EVERY PULSE, WHICH IS WHAT "CONTINUOUSLY" MEANS.
	// `UCataclysmSkillEffects::ApplyNamedEffect` refreshes rather than stacks, so
	// an enemy standing in the ring carries one Shred whose clock restarts every
	// second, and an enemy that walks out keeps it for the rest of its own
	// duration and then loses it. That is the same shape
	// `ACataclysmGroundZone::Sweep` uses for the curse it lays, and it says so
	// there for the same reason.
	//
	// AFTER THE BLOW RATHER THAN BEFORE IT, matching
	// `UCataclysmStrikeSkill::SwingOnce`: a Shred cutting resistance must not
	// also reduce the damage of the pulse that applied it.
	//
	// INERT FOR AN AURA NAMING NO EFFECT, which is every other aura in the
	// sheet: `NamedEffectTags` answers an empty list.
	//
	// AT THE MAGNITUDE A ROW MAKING THE AURA MORE EFFECTIVE RAISES IT TO. Ruled
	// 2026-10-13. `ApplyNamedEffectsTo` reads `Params.EffectMagnitude`, so the
	// raised figure stands in that field for this loop and no longer; the
	// pulse's blow above, which reads the same field for a pin, has been dealt.
	// The effect's own rule then takes the raised figure as it would any other:
	// Shred cuts no resistance below nought, and states the whole figure.
	//
	// A ROW NAMING AN EFFECT AND NO MAGNITUDE is laid at the Status Effects
	// sheet's figure, which is not raised. No aura is such a row.
	{
		TGuardValue<float> Raised(Params.EffectMagnitude,
								  MoreEffective(Params.EffectMagnitude));
		for (AActor* Target : Struck)
		{
			ApplyNamedEffectsTo(Target);
		}
	}

	// AND WHAT A ROW HOLDS ON WHAT STANDS INSIDE: War's Blood and Iron, 2026-11-25. Inside any ring, Hive Mind's
	// included: a share is the larger, not the sum, so it is held once.
	HoldSharesInside(Struck);

	// AND WHAT A BOSS INSIDE HAS LOST SINCE THE LAST PULSE FEEDS THE CASTER: the Void's Feeding Dark.
	// AND EACH OTHER ENEMY THAT HAS FALLEN BELOW HALF, WHEN A ROW SAYS SO (2026-12-23).
	Feed(NoteWhatBossesLost(Struck), NoteWhoFellBelowHalf(Struck));

	// AND THE ALLIES INSIDE ARE HELPED. Conflagration: "allies within it deal 8%
	// increased fire damage." The aura never looked for an ally at all before
	// this, though `UCataclysmTargeting::FindAlliesInSphere` had existed for it
	// and said so in its own header.
	HelpAlliesInside();

	// AND GIVEN ITS CASTER'S IMMUNITIES, when the caster wears the row for it. AN AURA SET ON AN ENEMY GIVES ITS CASTER
	// NO IMMUNITY, so it has none to share (DEM-FST-U-4, 2026-12-14).
	if (bSetOnAnEnemy)
	{
		StopSharingImmunities();
	}
	else
	{
		ShareImmunitiesWithAlliesInside();
	}

	++Pulses;
	return Inside.Num();
}

const TCHAR* UCataclysmAuraSkill::AuraGrowsWhereEnemiesDieWithinMetresStat =
	TEXT("aura_grows_where_enemies_die_within_metres");
const TCHAR* UCataclysmAuraSkill::AuraGrowsMostPlacesStat = TEXT("aura_grows_most_places");

const TCHAR* UCataclysmAuraSkill::AuraStrikesMostArmouredPercentStat = TEXT("aura_strikes_most_armoured_percent");

float UCataclysmAuraSkill::StrikesMostArmouredPercentWithRows() const
{
	// ASKED WITH THE AURA'S OWN TAGS: the row names Blood and Iron's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(AuraStrikesMostArmouredPercentStat), SkillTags, 0.0f))
				: 0.0f;
}

float UCataclysmAuraSkill::ArmourNowOf(const AActor* Enemy)
{
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
	if (!Theirs || !Theirs->HasAttributeSetForAttribute(UCataclysmCombatAttributeSet::GetArmorAttribute()))
	{
		return 0.0f;
	}
	// THE ATTRIBUTE, AND WHAT IS LAID ON IT AND TAKEN FROM IT, as a blow's armour step weighs them
	// (`UCataclysmDamageCalculation`), without what only a blow can say: what the attacker ignores.
	const float Own = FMath::Max(0.0f, Theirs->GetNumericAttribute(UCataclysmCombatAttributeSet::GetArmorAttribute()));
	const float Increased = UCataclysmAbilitySystemComponent::PlacedArmourIncreasedPercentOn(Theirs);
	const float Removed = FMath::Clamp(Theirs->ArmourRemovedPercentNow(), 0.0f, 100.0f);
	return Own * (1.0f + Increased / 100.0f) * (1.0f - Removed / 100.0f);
}

AActor* UCataclysmAuraSkill::StrikeTheMostArmoured()
{
	AActor* Self = Avatar();
	const float Percent = StrikesMostArmouredPercentWithRows();
	if (!Self || Percent <= 0.0f || !IsActive())
	{
		return nullptr;
	}

	// THE MOST ARMOUR NOW, A TIE TO THE NEAREST THE RING'S CENTRE.
	const FVector Centre = PulseCentre();
	AActor* Chosen = nullptr;
	float Most = -1.0f;
	double NearestSquared = TNumericLimits<double>::Max();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Centre, ScaledRadiusCm()))
	{
		if (!IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy))
		{
			continue;
		}
		const float Armour = ArmourNowOf(Enemy);
		const double Squared = FVector::DistSquared(Enemy->GetActorLocation(), Centre);
		const bool bMore = Armour > Most + KINDA_SMALL_NUMBER;
		const bool bTiedAndNearer = FMath::IsNearlyEqual(Armour, Most, KINDA_SMALL_NUMBER) && Squared < NearestSquared;
		if (bMore || bTiedAndNearer)
		{
			Chosen = Enemy;
			Most = Armour;
			NearestSquared = Squared;
		}
	}
	if (!Chosen)
	{
		return nullptr;
	}

	// ONE BLOW, A USE OF ITS OWN, WITH BLEED AT 100%: the row's ailment stated for this blow alone.
	BeginANewUse();
	{
		TGuardValue<bool> AfterTheCast(bHitsAfterTheCast, true);
		TGuardValue<FString> Bleeds(Params.Ailment, FString(TEXT("Bleed")));
		TGuardValue<float> Always(Params.AilmentChancePercent, 100.0f);
		HitTargets(TArray<AActor*>{Chosen}, MoreEffective(Percent));
	}
	if (IsValid(Chosen) && BlowLandedOn(Chosen))
	{
		DrawOnTheStruck(TArray<AActor*>{Chosen}, Centre);
	}
	++MostArmouredStrikes;
	LastMostArmouredStruck = Chosen;
	UE_LOG(LogCataclysm, Log, TEXT("'%s' struck '%s', the most armoured inside (%.1f), for %.0f%%."), *SkillName,
		   *GetNameSafe(Chosen), Most, Percent);
	return Chosen;
}

TArray<TWeakObjectPtr<UCataclysmAuraSkill>> UCataclysmAuraSkill::SetOnEnemies;

const TCHAR* UCataclysmAuraSkill::AuraSetOnEnemyWithinMetresStat = TEXT("aura_set_on_enemy_within_metres");

float UCataclysmAuraSkill::SetOnEnemyWithinCm() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine ? FMath::Max(0.0f, Mine->StatForSkill(FName(AuraSetOnEnemyWithinMetresStat), SkillTags, 0.0f)) * 100.0f
				: 0.0f;
}

bool UCataclysmAuraSkill::SetOnTheAimedEnemy()
{
	AActor* Self = Avatar();
	const float ReachCm = SetOnEnemyWithinCm();
	if (!Self || ReachCm <= 0.0f)
	{
		return false;
	}
	// THE ENEMY WITHIN REACH NEAREST THE AIM, as Unbroken's ring chooses.
	TArray<AActor*> InReach =
		UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Self->GetActorLocation(), ReachCm);
	InReach.RemoveAll([](const AActor* Enemy) { return UCataclysmSkillEffects::IsDead(Enemy); });
	if (InReach.IsEmpty())
	{
		UE_LOG(LogCataclysm, Log, TEXT("'%s' found no enemy within %.0fcm to be set on, and goes up on its caster."),
			   *SkillName, ReachCm);
		return false;
	}
	const FVector Aim = AimPoint();
	InReach.Sort([&Aim](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Aim) < FVector::DistSquared(B.GetActorLocation(), Aim);
	});
	Host = InReach[0];
	PyreAt = InReach[0]->GetActorLocation();
	bSetOnAnEnemy = true;
	SetOnEnemies.RemoveAll([](const TWeakObjectPtr<UCataclysmAuraSkill>& Aura) { return !Aura.IsValid(); });
	SetOnEnemies.AddUnique(this);
	UE_LOG(LogCataclysm, Log, TEXT("'%s' was set on %s."), *SkillName, *GetNameSafe(InReach[0]));
	return true;
}

FVector UCataclysmAuraSkill::PulseCentre()
{
	if (!bSetOnAnEnemy)
	{
		// THE CASTER, OR THE MINION A ROW STANDS IT AROUND (DTH-ALL-A-4, 2026-12-19).
		return RingCentre();
	}
	// IT FOLLOWS THE ENEMY WHILE THAT LIVES, AND STAYS WHERE IT DIED (the coordinating session's judgement, 2026-12-14).
	const AActor* On = Host.Get();
	if (On && !UCataclysmSkillEffects::IsDead(On))
	{
		PyreAt = On->GetActorLocation();
	}
	return PyreAt;
}

const TCHAR* UCataclysmAuraSkill::AuraStandsAroundPermanentMinionStat = TEXT("aura_stands_around_permanent_minion");
const TCHAR* UCataclysmAuraSkill::MinionsReplicateYourAurasStat = TEXT("minions_replicate_your_auras");

bool UCataclysmAuraSkill::ReplicatedOnMinions() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine && Mine->StatForSkill(FName(MinionsReplicateYourAurasStat), SkillTags, 0.0f) > 0.0f;
}

bool UCataclysmAuraSkill::StandsAroundAPermanentMinion() const
{
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	return Mine && Mine->StatForSkill(FName(AuraStandsAroundPermanentMinionStat), SkillTags, 0.0f) > 0.0f;
}

FVector UCataclysmAuraSkill::RingCentre()
{
	const AActor* Self = Avatar();
	if (!Self)
	{
		return FVector::ZeroVector;
	}
	const AActor* On = MinionHost.Get();
	if (On && UCataclysmNecromancerArmy::IsPermanentMinion(On))
	{
		return On->GetActorLocation();
	}

	// NONE, OR IT DIED: THE NEXT NEAREST THE CASTER, or the caster with none (ruled 2026-12-19). `ThingsCommandedBy`
	// answers nearest first and leaves out the dead. Not while the ring is set on an enemy: that row moves it there.
	const bool bHadOne = MinionHost.IsValid() || On != nullptr;
	MinionHost.Reset();
	if (!bSetOnAnEnemy && StandsAroundAPermanentMinion())
	{
		for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(Self))
		{
			if (UCataclysmNecromancerArmy::IsPermanentMinion(Each))
			{
				MinionHost = Each;
				UE_LOG(LogCataclysm, Log, TEXT("'%s' stands around %s."), *SkillName, *GetNameSafe(Each));
				return Each->GetActorLocation();
			}
		}
		if (bHadOne)
		{
			UE_LOG(LogCataclysm, Log, TEXT("'%s' lost its minion and stands around its caster."), *SkillName);
		}
	}
	return Self->GetActorLocation();
}

void UCataclysmAuraSkill::NoteBlowTakenByItsHost()
{
	const AActor* On = Host.Get();
	// NOT ITS OWN PULSE: the pyre's blow on the enemy it is set on is not a hit that enemy took for the count (ruled
	// 2026-12-17), or every pulse would make the next one 8% hotter with nobody else striking.
	if (!bHeld || !bSetOnAnEnemy || !On || UCataclysmSkillEffects::IsDead(On) || bInItsOwnPulse)
	{
		return;
	}
	++BlowsTaken;
	ShowHowHotItIs();
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' is set on %s, which was struck: %d hits hotter."), *SkillName,
		   *GetNameSafe(On), BlowsTaken);
}

float UCataclysmAuraSkill::NoteBlowTaken(float DealtToHealth)
{
	// A BLOW TAKEN WHILE THE AURA IS NOT UP IS NOT THIS AURA'S BUSINESS. The
	// ability instance is per actor and outlives its activation, so it can be
	// found by the dispatcher's walk over the running abilities only while it is
	// running -- but a pulse that ended the aura for lack of mana can still be
	// on the stack when a blow arrives.
	//
	// SET ON AN ENEMY, IT COUNTS THAT ENEMY'S BLOWS AND NOT ITS CASTER'S, and gives its caster nothing back
	// (DEM-FST-U-4, 2026-12-14): `NoteBlowTakenByItsHost`.
	if (!bHeld || bSetOnAnEnemy)
	{
		return 0.0f;
	}

	// COUNTED EVEN FOR AN AURA THAT READS NEITHER PARAMETER, which is
	// Conflagration. The count is one integer and a row that does not name
	// `HitTaken` never reads it, so gating the count on the row would only make
	// the number wrong for anything that later wanted to look at it. The same
	// reasoning `UCataclysmStrikeSkill::NoteBlowTakenWhileHolding` gives.
	++BlowsTaken;
	ShowHowHotItIs();

	if (Params.HealthFromHitTaken <= 0.0f || DealtToHealth <= 0.0f)
	{
		return 0.0f;
	}

	UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(Avatar());
	if (!AbilitySystem)
	{
		return 0.0f;
	}

	// "RETURNS HEALTH EQUAL TO 25% OF THE DAMAGE THAT HIT DEALT."
	//
	// OF WHAT REACHED HEALTH, NOT OF WHAT WAS SENT. `NoteBlowTaken`'s header
	// says which figure travels and why: it is the same one the design defines
	// leech against -- "the damage the target really took, after its
	// resistances, armour and block, not the damage that was sent". A share of
	// what was sent would pay out on a blow that was entirely stopped.
	//
	// AT ONCE RATHER THAN OVER THREE SECONDS. Leech in this project pays out
	// over time and this is not leech: leech is what a hit gives back to whoever
	// LANDED it, and this is what a hit gives back to whoever TOOK it. The row
	// says "returns health", with no duration, against the design's leech
	// section which states one.
	//
	// THROUGH `UCataclysmRegeneration::TopUp`, LIKE EVERY OTHER HEAL OF HEALTH.
	// Issues #1607 and #1608, ruled 2026-09-30. So this heal obeys:
	// - the healing ceiling, then what is reserved: Point of No Return's "You
	//   cannot be healed above 50% of your maximum health" did not hold here
	//   until then;
	// - the received-healing reduction, which the dungeon modifier Death's
	//   Embrace writes, and which the project owner ruled on 2026-09-12 covers
	//   this route;
	// - and the design's "Healing removes Fervour at the same rate", which names
	//   no source. Until this change the health returned here removed no Fervour.
	// The held-swing forbid comes with it and never refuses this: only the
	// Greatsword's The Whole Weight sets it, and a character holds one weapon.
	//
	// NO HEALING TAGS, as leech passes none, so no passive node is scoped to
	// this heal.
	//
	// WHAT ARRIVED IS READ OFF HEALTH, because `TopUp` does not return it.
	//
	// THE PYRE'S DAMAGE STILL RISES. `BlowsTaken` is counted above this, and the
	// row ties its 8% per hit to the hits taken rather than to the health
	// returned, so a reduction that cuts the healing does not cut the damage.
	//
	// AND A ROW MAY MAKE A HEALING SKILL RESTORE MORE. Ruled 2026-10-09:
	// "Healing skills restore 30%-60% more HP", and Living Pyre is a healing
	// skill. The amount offered is multiplied before `TopUp` has it, so every
	// rule above still applies to the larger amount: 25% of a blow with 60%
	// more is 40% of it. Asked of this aura's holder.
	//
	// AND A ROW MAY MAKE THE AURA MORE EFFECTIVE. Ruled 2026-10-13: "Your auras
	// are 20%-50% more effective". The share returned is one of the five figures
	// that row multiplies: 25% with 50% more is 37.5% of the blow. It is settled
	// before the healing row above multiplies the amount, so a holder of both
	// rows has both: 37.5% with 60% more is 60% of the blow.
	const float Given =
		RestoreAsAHealingSkill(*AbilitySystem, DealtToHealth * MoreEffective(Params.HealthFromHitTaken) / 100.0f);
	if (Given <= 0.0f)
	{
		return 0.0f;
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("'%s' returned %.1f health from a blow that dealt %.1f, and is now "
			 "%d hits hotter."),
		*SkillName, Given, DealtToHealth, BlowsTaken);

	return Given;
}

float UCataclysmAuraSkill::RestoreAsAHealingSkill(UAbilitySystemComponent& AbilitySystem, float Amount)
{
	// THE ONE PLACE AN AURA RESTORES HEALTH, for Living Pyre and Feeding Dark. `NoteBlowTaken` above says why each step
	// is here.
	using Vitals = UCataclysmVitalAttributeSet;
	const float Before = AbilitySystem.GetNumericAttribute(Vitals::GetHealthAttribute());
	const float Offered = UCataclysmRegeneration::HealingSkillAmount(AbilitySystem, Amount);
	UCataclysmRegeneration::TopUp(AbilitySystem, Vitals::GetHealthAttribute(),
								  Vitals::GetMaxHealthAttribute(), Offered);
	const float Given = AbilitySystem.GetNumericAttribute(Vitals::GetHealthAttribute()) - Before;
	if (Given <= 0.0f)
	{
		return 0.0f;
	}
	HealthReturned += Given;

	// AND A SHARE OF THE HEALTH RETURNED ARRIVES AS ENERGY SHIELD. Ruled
	// 2026-10-09: "Healing skills also restore 10%-20% of the healed amount as
	// energy shield". OF `Given`, THE HEALTH THAT ARRIVED, and not of `Offered`:
	// a return cut by the healing ceiling or by a reduction gives a smaller
	// shield, and the return above this line has already left when nothing
	// arrived. The shield is not part of what this function answers, which
	// stays the health returned.
	UCataclysmRegeneration::GiveHealingSkillShield(AbilitySystem, Given);
	return Given;
}

const TCHAR* UCataclysmAuraSkill::AuraPaysBelowHalfHealthPercentStat = TEXT("aura_pays_below_half_health_percent");
const TCHAR* UCataclysmAuraSkill::AuraDeathsLengthenSupportSecondsStat = TEXT("aura_deaths_lengthen_support_seconds");
const TCHAR* UCataclysmAuraSkill::AuraDeathsLengthenSupportMostSecondsStat =
	TEXT("aura_deaths_lengthen_support_most_seconds");

int32 UCataclysmAuraSkill::NoteWhoFellBelowHalf(const TArray<AActor*>& InsideNow) const
{
	if (Params.DeathHealthPercent <= 0.0f || FromWornRows(AuraPaysBelowHalfHealthPercentStat) <= 0.0f)
	{
		return 0;
	}
	int32 Fell = 0;
	for (AActor* Enemy : InsideNow)
	{
		ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
		if (!Creature || !Creature->NoteFellBelowHalfForFeedingDark(HealthShareOf(Creature)))
		{
			continue;
		}
		++Fell;
		// A FIRST BITE OUT OF ONE THAT LIVES. One that died is shown by its death.
		if (const AActor* Self = Fell <= CataclysmSkillVisualRows::StruckAtOnce ? Avatar() : nullptr;
			Self && !UCataclysmSkillEffects::IsDead(Creature) && !AtNoHealth(Creature))
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Eaten, Creature->GetActorLocation(), Self->GetActorLocation(), Creature);
		}
	}
	return Fell;
}

void UCataclysmAuraSkill::LengthenWhatIsLeft(float Seconds)
{
	// A TIMED AURA ONLY: one held until it is switched off has no such timer. Nor one finishing now.
	UWorld* World = GetWorld();
	const float Remaining = World ? World->GetTimerManager().GetTimerRemaining(FinishTimer) : 0.0f;
	if (Seconds > 0.0f && Remaining > 0.0f)
	{
		World->GetTimerManager().SetTimer(FinishTimer, this, &UCataclysmAuraSkill::Finish, Remaining + Seconds,
										  /*bLoop=*/false);
	}
}

void UCataclysmAuraSkill::LengthenRunningSupport() const
{
	const float Seconds = FromWornRows(AuraDeathsLengthenSupportSecondsStat);
	const float Most = FromWornRows(AuraDeathsLengthenSupportMostSecondsStat);
	const FGameplayTag Support = FGameplayTag::RequestGameplayTag(TEXT("Slot.Support"), /*ErrorIfNotFound=*/false);
	const UAbilitySystemComponent* Mine = GetAbilitySystemComponentFromActorInfo();
	if (Seconds <= 0.0f || Most <= 0.0f || !Mine || !Support.IsValid())
	{
		return;
	}
	for (const FGameplayAbilitySpec& Spec : Mine->GetActivatableAbilities())
	{
		UCataclysmSkillTemplate* Running = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (Running && Running->IsActive() && Running->SkillTags.HasTag(Support))
		{
			Running->LengthenedByADeath(Seconds, Most);
		}
	}
	// AND THE GROUND THEY LEFT, WHOSE USE IS OVER: Gravity Well.
	for (TActorIterator<ACataclysmGroundZone> Zone(GetWorld()); Zone; ++Zone)
	{
		const float Adds = IsValid(*Zone) ? FMath::Min(Seconds, Most - Zone->SecondsAddedByDeaths) : 0.0f;
		if (Adds > KINDA_SMALL_NUMBER && Zone->GetOwner() == Avatar() && Zone->GetLifeSpan() > 0.0f
			&& Zone->SkillTagsItWasLeftWith.HasTag(Support))
		{
			Zone->SecondsAddedByDeaths += Adds;
			Zone->LastFor(Zone->GetLifeSpan() + Adds);
		}
	}
	// AND THE CURSES THEY LAID, WHOSE USE IS OVER TOO: Unmaking, and every other Support curse of the user's.
	UCataclysmSupportCurses::LengthenAllOf(Avatar(), Seconds, Most);
}

void UCataclysmAuraSkill::Feed(int32 Times, int32 TimesByWounds)
{
	UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Avatar()));
	if (Times + TimesByWounds <= 0 || !Mine || UCataclysmSkillEffects::IsDead(Avatar()))
	{
		return;
	}
	TimesFed += Times;
	TimesFedByWounds += TimesByWounds;
	const float Pays = Times + TimesByWounds * FromWornRows(AuraPaysBelowHalfHealthPercentStat) / 100.0f;

	// "YOU RECOVER 2% OF YOUR MAXIMUM HEALTH", as a healing skill's health is recovered (the coordinating session's
	// ruling of 2026-12-21).
	const float Maximum = Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Given =
		RestoreAsAHealingSkill(*Mine, Maximum * MoreEffective(Params.DeathHealthPercent) / 100.0f * Pays);

	// "AND THE REMAINING COOLDOWNS OF YOUR SKILLS BECOME 0.5 SECONDS SHORTER": every skill's, on a key or off it,
	// through the same reduction a row's `cooldown_reduce_all` makes. `Percent` holds the seconds.
	FCataclysmPoolAction Shorter;
	Shorter.CooldownReduce = ECataclysmCooldownReset::All;
	Shorter.Percent = MoreEffective(Params.DeathCooldownSeconds) * Pays;
	Mine->ReduceCooldowns(Shorter);

	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' fed %.1f times: %.1f health and %.2f seconds off every cooldown."),
		   *SkillName, Pays, Given, Shorter.Percent);
}

TArray<AActor*> UCataclysmAuraSkill::EnemiesInsideAnyRing()
{
	const AActor* Self = Avatar();
	TArray<AActor*> Inside =
		UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, PulseCentre(), ScaledRadiusCm());
	for (const AActor* Follower : FollowersWithARing())
	{
		for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Follower->GetActorLocation(),
																	   ScaledRadiusCm()))
		{
			Inside.AddUnique(Enemy);
		}
	}
	return Inside;
}

TArray<AActor*> UCataclysmAuraSkill::FollowersWithARing() const
{
	TArray<AActor*> Followers;
	if (!bSetOnAnEnemy && ReplicatedOnMinions())
	{
		Followers = UCataclysmCommand::ThingsCommandedBy(Avatar());
		Followers.RemoveAll([this](const AActor* Follower)
		{
			return !IsValid(Follower) || Follower == MinionHost.Get();
		});
	}
	return Followers;
}

int32 UCataclysmAuraSkill::NoteWhatBossesLost(const TArray<AActor*>& InsideNow)
{
	if (Params.BossHealthStepPercent <= 0.0f)
	{
		return 0;
	}
	int32 Times = 0;
	TSet<TWeakObjectPtr<AActor>> Now;
	for (AActor* Enemy : InsideNow)
	{
		ACataclysmEnemyCharacter* Boss = Cast<ACataclysmEnemyCharacter>(Enemy);
		const float HealthPercent = HealthShareOf(Enemy);
		if (!Boss || !Boss->IsBoss() || HealthPercent < 0.0f)
		{
			continue;
		}
		// ONLY WHAT IT LOST WHILE INSIDE: a Boss that has just come in is measured now and pays from here on.
		const int32 Steps = Boss->NoteHealthForFeedingDark(HealthPercent, BossesInside.Contains(Enemy),
														   Params.BossHealthStepPercent);
		Times += Steps;
		if (const AActor* Self = Steps > 0 ? Avatar() : nullptr)
		{
			DrawItsOwnEffects(ECataclysmVisualMoment::Eaten, Boss->GetActorLocation(), Self->GetActorLocation(), Boss);
		}
		Now.Add(Enemy);
	}
	BossesInside = MoveTemp(Now);
	return Times;
}

bool UCataclysmAuraSkill::IsHelping(const AActor* Ally) const
{
	// A raw const pointer cannot key a TMap of weak pointers directly, so the
	// comparison is done the long way round rather than casting the constness
	// away.
	for (const TPair<TWeakObjectPtr<AActor>, int32>& Helped : HelpedAllies)
	{
		if (Helped.Key.Get() == Ally)
		{
			return true;
		}
	}
	return false;
}

void UCataclysmAuraSkill::HelpAlliesInside()
{
	AActor* Self = Avatar();
	// `AllyMoreDamage` FIRST: Death's Pall of Ending, the owner's ruling of 2026-11-25, "make it 10% more". A row
	// states one of the two, and five auras keep `AllyIncreasedDamage` as the increase it was.
	const bool bMore = Params.AllyMoreDamage > 0.0f;
	const float Figure = bMore ? Params.AllyMoreDamage : Params.AllyIncreasedDamage;
	if (Figure <= 0.0f || !Self)
	{
		return;
	}

	// AROUND THE CASTER, OR THE MINION A ROW STANDS THE RING AROUND (DTH-ALL-A-4, 2026-12-19).
	const FVector Centre = RingCentre();
	const TArray<AActor*> Allies = UCataclysmTargeting::FindAlliesInSphere(
		GetWorld(), Self, Centre, ScaledRadiusCm());

	// WHO SHOULD BE CARRYING IT AFTER THIS PULSE. Built first so the two passes
	// below -- give to the new ones, take back from the ones who left -- are
	// decided against one answer rather than two searches a moment apart.
	//
	// AN ALLY THAT REFUSES BUFFS FROM ALLIES SHOULD NOT. Ruled 2026-10-19, "You
	// cannot benefit from buffs applied by allies": one already helped is in
	// `Leaving` below and loses the bonus at this pulse, as one that walked out
	// does.
	TSet<AActor*> ShouldCarry;
	ShouldCarry.Reserve(Allies.Num() + 1);
	for (AActor* Ally : Allies)
	{
		if (IsValid(Ally) && !UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies(Ally))
		{
			ShouldCarry.Add(Ally);
		}
	}
	// AND THE CASTER, FOR THE MORE: the owner's "you, your minions and your allies within it", ruled for Death on
	// 2026-11-25. Never refused: a character's own buffs never ask `RefusesBuffsFromAllies`. Never for the increase,
	// which reached allies only and still does.
	// AND WITH THE RING AROUND A MINION, ONLY WHILE THE CASTER STANDS INSIDE IT, as any ally (DTH-ALL-A-4, a judgement of
	// the building session).
	if (bMore && (!MinionHost.IsValid() || FVector::Dist2D(Self->GetActorLocation(), Centre) <= ScaledRadiusCm()))
	{
		ShouldCarry.Add(Self);
	}

	// TAKE IT BACK FROM WHOEVER WALKED OUT, and drop any key whose actor has
	// gone. A dead ally is removed with its owner rather than reached for.
	TArray<TWeakObjectPtr<AActor>> Leaving;
	for (const TPair<TWeakObjectPtr<AActor>, int32>& Helped : HelpedAllies)
	{
		AActor* Ally = Helped.Key.Get();
		if (!IsValid(Ally) || !ShouldCarry.Contains(Ally))
		{
			Leaving.Add(Helped.Key);
		}
	}
	for (const TWeakObjectPtr<AActor>& Gone : Leaving)
	{
		if (AActor* Ally = Gone.Get())
		{
			if (UCataclysmAbilitySystemComponent* Abilities =
					Cast<UCataclysmAbilitySystemComponent>(
						UCataclysmTargeting::AbilitySystemOf(Ally)))
			{
				Abilities->RemoveStatModifier(HelpedAllies[Gone]);
			}
		}
		HelpedAllies.Remove(Gone);
	}

	// AND GIVE IT TO WHOEVER ARRIVED. An ally already carrying it is skipped
	// rather than given a second modifier, which is the one way this could
	// silently stack a bonus without limit.
	for (AActor* Ally : ShouldCarry)
	{
		if (IsHelping(Ally))
		{
			continue;
		}

		UCataclysmAbilitySystemComponent* Abilities =
			Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Ally));
		if (!Abilities)
		{
			continue;
		}

		// THE ADDITIVE BUCKET, BECAUSE THE ROW SAYS `increased`. See the
		// parameter's own header: that word is reserved in this project for the
		// sum every gear affix and passive node joins.
		//
		// `SkillBuff` AS THE SOURCE, matching `UCataclysmSelfBuffSkill::
		// GrantIncrease`. The source decides whether a modifier is allowed into
		// the `More` bucket at all, and this one is not asking for that bucket.
		//
		// AND THE MORE BUCKET FOR `AllyMoreDamage`, BECAUSE THAT ROW SAYS `more`: a separate multiplier. `SkillBuff` is a
		// source that may grant More.
		FCataclysmStatModifier Modifier;
		Modifier.Bucket = bMore ? ECataclysmStatBucket::More : ECataclysmStatBucket::Increased;
		Modifier.Source = ECataclysmModifierSource::SkillBuff;
		// MORE OF IT WHEN A ROW MAKES THE CASTER'S AURAS MORE EFFECTIVE. Ruled
		// 2026-10-13. Settled when the ally is given the bonus: an ally already
		// carrying it keeps the figure it was given until it leaves the ring or
		// the aura ends.
		//
		// AND MORE AGAIN WHEN A ROW MAKES THE CASTER'S BUFFS MORE POTENT. Ruled
		// 2026-10-13: this bonus is a buff a skill of the caster's lays on its
		// allies, so both rows apply to it and multiply. 8 with 50% more
		// effective and 40% more potent is 16.8.
		const float Effective = MoreEffective(Figure);
		Modifier.Value = UCataclysmSelfBuffSkill::MorePotent(Self, SkillTags, Effective);

		// SCOPED TO NOTHING, SO IT RAISES ALL DAMAGE. Ruled 2026-10-25 (Q-P2) on
		// the owner's "Make them generic": Conflagration carries
		// `Element.Demonic` and an ally inside it is raised on a blow of every
		// element. Until then the modifier required the aura's own element.
		const int32 Handle = Abilities->AddStatModifier(Modifier);
		if (Handle != 0)
		{
			HelpedAllies.Add(Ally, Handle);
		}
	}
}

void UCataclysmAuraSkill::ShareImmunitiesWithAlliesInside()
{
	AActor* Self = Avatar();
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Self));
	if (!Self || !Mine || Params.Immune.IsEmpty()
		|| Mine->StatForSkill(FName(UCataclysmAbilitySystemComponent::AuraSharesImmunitiesStat),
							  FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		StopSharingImmunities();
		return;
	}

	TArray<FString> Kinds;
	Params.Immune.ParseIntoArray(Kinds, TEXT(","));
	const float Seconds = 2.0f * (Params.Interval > 0.0f ? Params.Interval : 1.0f);

	TArray<TWeakObjectPtr<AActor>> Inside;
	for (AActor* Ally : UCataclysmTargeting::FindAlliesInSphere(
			 GetWorld(), Self, RingCentre(), ScaledRadiusCm()))
	{
		UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Ally));
		// AND AN ALLY THAT REFUSES BUFFS FROM ALLIES IS GRANTED NOTHING. Ruled
		// 2026-10-19: left out of `Inside`, so what it already holds of this aura
		// is taken back below at this pulse, as from an ally that walked out.
		if (!IsValid(Ally) || !Theirs || UCataclysmSkillEffects::IsDead(Ally)
			|| UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies(Ally))
		{
			continue;
		}
		for (FString Kind : Kinds)
		{
			Kind.TrimStartAndEndInline();
			Theirs->GrantImmunity(FName(*Kind), this, Seconds);
		}
		Inside.Add(Ally);
	}

	// TAKEN BACK FROM WHOEVER WALKED OUT, at this pulse and not when it lapses.
	for (const TWeakObjectPtr<AActor>& Was : ImmuneAllies)
	{
		if (!Inside.Contains(Was))
		{
			if (UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(
					UCataclysmTargeting::AbilitySystemOf(Was.Get())))
			{
				Theirs->RevokeImmunitiesFrom(this);
			}
		}
	}
	ImmuneAllies = MoveTemp(Inside);
}

void UCataclysmAuraSkill::StopSharingImmunities()
{
	for (const TWeakObjectPtr<AActor>& Was : ImmuneAllies)
	{
		if (UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Was.Get())))
		{
			Theirs->RevokeImmunitiesFrom(this);
		}
	}
	ImmuneAllies.Reset();
}

void UCataclysmAuraSkill::HoldSharesInside(const TArray<AActor*>& EnemiesInside)
{
	AActor* Self = Avatar();
	const bool bAnyShare = Params.EnemyArmourRemoved > 0.0f || Params.EnemyMovementSpeedReduced > 0.0f
		|| Params.AllyMovementSpeed > 0.0f || !Params.AllyImmune.IsEmpty();
	if (!Self || !bAnyShare)
	{
		return;
	}

	// FOR TWO PULSES, RENEWED EVERY PULSE, so a character that walks out keeps it two pulses more and then loses it:
	// the coordinating session's ruling of 2026-11-25, the same span the aura's shared immunities are granted for.
	const float Seconds = 2.0f * (Params.Interval > 0.0f ? Params.Interval : 1.0f);
	auto Remember = [this](AActor* Who) { SharedWith.AddUnique(Who); };

	// THE ENEMIES: armour removed and movement slowed, each raised by a row making the caster's auras more
	// effective, as the aura's other figures are (ruled 2026-11-25).
	const float Armour = MoreEffective(Params.EnemyArmourRemoved);
	const float Slower = MoreEffective(Params.EnemyMovementSpeedReduced);
	for (AActor* Enemy : EnemiesInside)
	{
		UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
		if (!IsValid(Enemy) || !Theirs || UCataclysmSkillEffects::IsDead(Enemy))
		{
			continue;
		}
		if (Armour > 0.0f)
		{
			Theirs->HoldAuraShare(ECataclysmAuraShareKind::ArmourRemoved, this, Armour, Seconds);
		}
		if (Slower > 0.0f)
		{
			Theirs->HoldAuraShare(ECataclysmAuraShareKind::MovementReduced, this, Slower, Seconds);
		}
		Remember(Enemy);
	}

	if (Params.AllyMovementSpeed <= 0.0f && Params.AllyImmune.IsEmpty())
	{
		return;
	}

	// THE CASTER AND EVERY ALLY INSIDE: faster, and what the row says they cannot be. The speed is a buff the caster's
	// skill lays, so a row making the caster's buffs more potent raises it too, as it raises an aura's damage bonus.
	// The caster's own immunity is the row's `Immune`, which `IsImmuneTo` reads off this running skill.
	const float Faster = UCataclysmSelfBuffSkill::MorePotent(Self, SkillTags, MoreEffective(Params.AllyMovementSpeed));
	TArray<FString> Kinds;
	Params.AllyImmune.ParseIntoArray(Kinds, TEXT(","));
	// AROUND THE RING'S CENTRE, AND THE CASTER ONLY WHILE INSIDE IT WHEN THAT IS A MINION (DTH-ALL-A-4, 2026-12-19).
	const FVector Centre = RingCentre();
	TArray<AActor*> Friends = UCataclysmTargeting::FindAlliesInSphere(
		GetWorld(), Self, Centre, ScaledRadiusCm());
	if (!MinionHost.IsValid() || FVector::Dist2D(Self->GetActorLocation(), Centre) <= ScaledRadiusCm())
	{
		Friends.Insert(Self, 0);
	}
	for (AActor* Friend : Friends)
	{
		const bool bCaster = Friend == Self;
		UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Friend));
		// AN ALLY THAT REFUSES BUFFS FROM ALLIES IS GIVEN NOTHING (ruled 2026-10-19); the caster never refuses its own.
		if (!IsValid(Friend) || !Theirs || UCataclysmSkillEffects::IsDead(Friend)
			|| (!bCaster && UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies(Friend)))
		{
			continue;
		}
		if (Faster > 0.0f)
		{
			Theirs->HoldAuraShare(ECataclysmAuraShareKind::MovementRaised, this, Faster, Seconds);
		}
		if (!bCaster)
		{
			for (FString Kind : Kinds)
			{
				Kind.TrimStartAndEndInline();
				Theirs->GrantImmunity(FName(*Kind), this, Seconds);
			}
		}
		Remember(Friend);
	}
}

void UCataclysmAuraSkill::ReleaseEveryShare()
{
	for (const TWeakObjectPtr<AActor>& Was : SharedWith)
	{
		if (UCataclysmAbilitySystemComponent* Theirs = Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Was.Get())))
		{
			Theirs->ReleaseAuraSharesFrom(this);
			Theirs->RevokeImmunitiesFrom(this);
		}
	}
	SharedWith.Reset();
}

void UCataclysmAuraSkill::OnSomeoneDied(const FCataclysmDeathNotice& Notice)
{
	AActor* Self = Avatar();
	AActor* Victim = Notice.Victim;
	if (!Self || !IsValid(Victim) || Victim == Self)
	{
		return;
	}

	// AN ENEMY OF THE CASTER'S, by the attitude every search compares (`UCataclysmTeams::AttitudeBetween`, which
	// `UCataclysmTargeting::MatchesAttitude` ends on). Not `IsHostileTo` itself: that refuses the dead, and the death
	// tag is on before this announcement is raised.
	if (UCataclysmTeams::AttitudeBetween(Self, Victim) != ETeamAttitude::Hostile)
	{
		return;
	}

	// THAT DIED INSIDE THE RING: where the death notice says it fell, against the ring as it stands now.
	const auto FellWithin = [&Notice, this](const FVector& Centre)
	{
		return FVector::DistSquared(Notice.Location, Centre) <= FMath::Square(ScaledRadiusCm());
	};
	// OR A FOLLOWER'S RING, with Hive Mind; what follows happens once however many rings it fell in (the coordinating
	// session's ruling of 2026-12-21).
	const bool bInARing = FellWithin(RingCentre()) || FollowersWithARing().ContainsByPredicate(
		[&FellWithin](const AActor* Follower) { return FellWithin(Follower->GetActorLocation()); });

	// AND MORE ARMS GROW THERE, WHEN A ROW SAYS SO, where it fell in a ring or among arms that had grown already.
	if (const float GrownCm = AreaFromWornRowsCm(AuraGrowsWhereEnemiesDieWithinMetresStat);
		GrownCm > 0.0f && GrownAt.Num() < FMath::RoundToInt(FromWornRows(AuraGrowsMostPlacesStat))
		&& (bInARing || GrownAt.ContainsByPredicate([&Notice, GrownCm](const FVector& Place)
			{ return FVector::DistSquared(Notice.Location, Place) <= FMath::Square(GrownCm); })))
	{
		GrownAt.Add(Notice.Location);
		ShowWhereItGrew();
	}

	if (!bInARing)
	{
		return;
	}

	// AND FEEDS THE CASTER. A BOSS ALSO PAYS FOR WHAT IT LOST SINCE THE LAST PULSE, which the killing blow
	// is part of.
	if (Params.DeathHealthPercent > 0.0f)
	{
		ACataclysmEnemyCharacter* Boss = Cast<ACataclysmEnemyCharacter>(Victim);
		const int32 LastSteps = Boss && BossesInside.Remove(Victim) > 0
			? Boss->NoteHealthForFeedingDark(0.0f, /*bLostInside=*/true, Params.BossHealthStepPercent)
			: 0;
		Feed(1 + LastSteps, NoteWhoFellBelowHalf({Victim}));
		DrawItsOwnEffects(ECataclysmVisualMoment::Eaten, Notice.Location, Self->GetActorLocation(), Victim);
		// AND THE CASTER'S RUNNING SUPPORT SKILLS LAST LONGER, WHEN A ROW SAYS SO (2026-12-23).
		LengthenRunningSupport();
	}

	if (Params.BurnPassesOnDeath <= 0.0f)
	{
		return;
	}

	// AND WAS BURNING: ANY BURN, NOT ONLY THIS AURA'S, and the strongest when it carried more than one -- an enemy
	// carries one application of an ailment, the strongest (`RunningAilmentOn`). The coordinating session's ruling of
	// 2026-11-25.
	UCataclysmSkillEffects::FRunningAilment Running;
	if (!UCataclysmSkillEffects::RunningAilmentOn(Victim, UCataclysmSkillEffects::BurnTag(), Running))
	{
		return;
	}

	// TO THE NEAREST OTHER LIVING ENEMIES WITHIN THE ROW'S METRES OF THE BODY, raised by a row making the caster's
	// auras more effective: as many as `BurnPassesOnDeathCount`, one with no row. The search is nearest first and asks
	// for one more than the count, so the body, should it be found, does not cost a recipient. The search refuses the
	// dead, so the body is never its own recipient. The copy carries the rate and the seconds left, credited to the
	// caster, and the receiver takes it by the ordinary rule for burns.
	const float RangeCm = MoreEffective(Params.BurnPassesOnDeath) * 100.0f;
	const int32 Count = BurnPassesOnDeathCount();
	int32 Tried = 0;
	for (AActor* Target :
		 UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Notice.Location, RangeCm, Count + 1))
	{
		if (Tried >= Count)
		{
			break;
		}
		if (Target == Victim)
		{
			continue;
		}
		++Tried;
		if (UCataclysmSkillEffects::ApplySpreadCopy(Self, Target, Running))
		{
			++BurnsPassedOn;
			DrawFireLeaping(Notice.Location, *Target);
			UE_LOG(LogCataclysm, Log, TEXT("%s: %s died burning in the ring; its burn of %.1f a second for %.1f s "
										   "passed to %s."),
				   *SkillName, *Victim->GetName(), Running.DamagePerSecond, Running.SecondsLeft, *Target->GetName());
		}
	}
}

const TCHAR* UCataclysmAuraSkill::BurnPassesOnDeathCountStat = TEXT("burn_passes_on_death_count");

int32 UCataclysmAuraSkill::BurnPassesOnDeathCount() const
{
	// `GetCurrentActorInfo`, for the reason `BouncesWithRows` gives.
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	const UCataclysmAbilitySystemComponent* Mine = Info
		? Cast<UCataclysmAbilitySystemComponent>(Info->AbilitySystemComponent.Get())
		: nullptr;
	const float Stated = Mine ? Mine->StatForSkill(FName(BurnPassesOnDeathCountStat), SkillTags, 1.0f) : 1.0f;
	return FMath::Max(1, FMath::FloorToInt(Stated + KINDA_SMALL_NUMBER));
}

const TCHAR* UCataclysmAuraSkill::AuraBecomesOneCallStat = TEXT("aura_becomes_one_call");

bool UCataclysmAuraSkill::BecomesOneCallWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Grave Muster's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(AuraBecomesOneCallStat), SkillTags, 0.0f) > 0.0f;
}

void UCataclysmAuraSkill::CarryTheCall()
{
	AActor* Self = Avatar();
	UWorld* World = Self ? Self->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	// A CALL MADE AGAIN BEFORE THE LAST ONE'S INCREASE RAN OUT REPLACES IT, so a minion never carries two.
	LetTheCarriedGo();

	// THE ENEMIES IN THE RADIUS, ONCE, at the row's figure for the row's seconds, through the aura's own named effects.
	{
		TGuardValue<float> Stronger(Params.EffectMagnitude, OneCallEffectPercent);
		TGuardValue<float> ForSeconds(Params.EffectDuration, OneCallEffectSeconds);
		for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Self->GetActorLocation(),
																		ScaledRadiusCm()))
		{
			if (IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				ApplyNamedEffectsTo(Enemy);
			}
		}
	}

	// AND THE CASTER'S MINIONS IN IT, each given the aura's ally increase as `HelpAlliesInside` gives it (the same
	// bucket, source and figure), but held for the skill's `Duration` wherever the minion goes.
	const float Figure = Params.AllyIncreasedDamage;
	if (Figure > 0.0f)
	{
		for (AActor* Ally : UCataclysmTargeting::FindAlliesInSphere(World, Self, Self->GetActorLocation(),
																	 ScaledRadiusCm()))
		{
			const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Ally);
			if (!Minion || UCataclysmSkillEffects::IsDead(Ally)
				|| UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies(Ally))
			{
				continue;
			}
			UCataclysmAbilitySystemComponent* Abilities =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Ally));
			if (!Abilities)
			{
				continue;
			}
			FCataclysmStatModifier Modifier;
			Modifier.Bucket = ECataclysmStatBucket::Increased;
			Modifier.Source = ECataclysmModifierSource::SkillBuff;
			Modifier.Value = UCataclysmSelfBuffSkill::MorePotent(Self, SkillTags, MoreEffective(Figure));
			if (const int32 Handle = Abilities->AddStatModifier(Modifier); Handle != 0)
			{
				CarriedByMinions.Add(Ally, Handle);
			}
		}
	}
	if (!CarriedByMinions.IsEmpty())
	{
		// BOUND TO NO OBJECT, AND TAKING THE INCREASE BACK WITHOUT THIS SKILL. The call ends the ability at once, and
		// `UGameplayAbility::EndAbility` clears every timer bound to the ability while the console variable
		// `AbilitySystem.ClearAbilityTimers` is on, which it is by default. Bound to the ability, the increase was never
		// taken back: the window's first run of `Cataclysm.GraveCalls.` found the minion still carrying it at 8.3 s.
		// Bound to the caster's body it would be lost if that body went first, and removal through this skill would
		// be lost if the ability were taken away (another skill put in its slot) within the 8 seconds. So the timer
		// keeps its own copy of each minion and handle and removes them through the minion's own ability system; a
		// minion already gone has nothing to remove. When the skill is still here, its record is emptied too. A second
		// call clears this handle first (`LetTheCarriedGo`), so nothing is removed twice.
		TArray<TPair<TWeakObjectPtr<AActor>, int32>> Given = CarriedByMinions.Array();
		World->GetTimerManager().SetTimer(
			CarriedTimer,
			FTimerDelegate::CreateLambda([WeakSkill = TWeakObjectPtr<UCataclysmAuraSkill>(this), Given]()
			{
				for (const TPair<TWeakObjectPtr<AActor>, int32>& Carried : Given)
				{
					if (UCataclysmAbilitySystemComponent* Abilities = Cast<UCataclysmAbilitySystemComponent>(
							UCataclysmTargeting::AbilitySystemOf(Carried.Key.Get())))
					{
						Abilities->RemoveStatModifier(Carried.Value);
					}
				}
				if (UCataclysmAuraSkill* Skill = WeakSkill.Get())
				{
					Skill->CarriedByMinions.Reset();
				}
			}),
			Params.Duration, /*bLoop=*/false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' was called once: %d minions carry its increase for %.1f s."),
		   *SkillName, CarriedByMinions.Num(), Params.Duration);
}

void UCataclysmAuraSkill::LetTheCarriedGo()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CarriedTimer);
	}
	for (const TPair<TWeakObjectPtr<AActor>, int32>& Carried : CarriedByMinions)
	{
		if (UCataclysmAbilitySystemComponent* Abilities = Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Carried.Key.Get())))
		{
			Abilities->RemoveStatModifier(Carried.Value);
		}
	}
	CarriedByMinions.Reset();
}

void UCataclysmAuraSkill::StopHelpingEveryone()
{
	for (const TPair<TWeakObjectPtr<AActor>, int32>& Helped : HelpedAllies)
	{
		AActor* Ally = Helped.Key.Get();
		if (!IsValid(Ally))
		{
			continue;
		}

		if (UCataclysmAbilitySystemComponent* Abilities =
				Cast<UCataclysmAbilitySystemComponent>(
					UCataclysmTargeting::AbilitySystemOf(Ally)))
		{
			Abilities->RemoveStatModifier(Helped.Value);
		}
	}
	HelpedAllies.Reset();
}

void UCataclysmAuraSkill::PulseTick()
{
	// EACH PULSE AFTER THE FIRST IS A USE OF ITS OWN (Q4 of the new-code drawbacks' slice 1, 2026-12-18): "Each of your
	// skills hits at most one enemy per use" lets each pulse strike one enemy, rather than a switched-on aura striking
	// one enemy for as long as it stays on. The first pulse is the switching on's own use.
	++PulsesMade;
	BeginANewUse();
	Pulse();
	DrawItsRings();
	DrawWhoIsInside();
}

int32 UCataclysmAuraSkill::PulsesInItsDuration() const
{
	// WITH THE SECONDS DEATHS HAVE ADDED (`LengthenedByADeath`), so a lengthened aura makes its last pulse as well.
	return Params.Duration > 0.0f
		? FMath::FloorToInt((Params.Duration + SecondsAddedByDeaths) / SecondsBetweenPulses() + UE_KINDA_SMALL_NUMBER)
		: 0;
}

float UCataclysmAuraSkill::SecondsBetweenPulses() const
{
	// WHAT ONE PULSE DEALS STAYS A WHOLE `Interval`'S WORTH (`Pulse`), so twice as many pulses deal twice as much.
	return IntervalWhenMadeTwice(Params.Interval > 0.0f ? Params.Interval : 1.0f, Params.Duration, /*bOneAtOnce=*/false);
}

void UCataclysmAuraSkill::Finish()
{
	// THE PULSE DUE AT THIS INSTANT, IF ITS TIMER HAS NOT MADE IT YET, as `UCataclysmStrikeSkill::Finish` makes its last
	// swing (issue #3019): every timed aura lasts a whole number of pulses, so the last pulse and this fall due together.
	// Living Pyre pulsed five times or six. NOT WITHOUT AN OWNER, for which `Pulse` itself comes here.
	if (IsActive() && Avatar() && PulsesMade < PulsesInItsDuration())
	{
		PulseTick();
		if (!IsActive())
		{
			return;
		}
	}
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
			   GetCurrentActivationInfo(), true, false);
}

void UCataclysmAuraSkill::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	bHeld = false;
	EndItsRings();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PulseTimer);
		World->GetTimerManager().ClearTimer(FinishTimer);
		// AND THE MOST ARMOURED ENEMY IS STRUCK NO MORE (WAR-ALL-A-2).
		World->GetTimerManager().ClearTimer(MostArmouredTimer);
	}
	// AND WHAT GREW OF IT GOES WITH IT.
	EndWhatGrew();

	// AND THE RESERVATION IS GIVEN BACK AT ONCE, ruled 2026-11-27: the mana is not refilled, only freed for
	// regeneration to fill. HERE, where every way an aura stops meets. An aura its holder let go because it no longer
	// fitted has had its hold taken away first (`ReleaseAurasThatNoLongerFit`), and that is how it knows why it ended.
	if (bTookAReservation)
	{
		if (UCataclysmAbilitySystemComponent* Reserving = Cast<UCataclysmAbilitySystemComponent>(
				ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr))
		{
			bEndedForLackOfMana = bWasCancelled && !Reserving->HoldsAuraReservation(this);
			Reserving->ReleaseAuraReservation(this);
		}
		bTookAReservation = false;
	}

	// AND EVERY ALLY GIVES THE BONUS BACK. Conflagration's is granted for as
	// long as the aura runs, so every way it can stop -- the second press, the
	// mana running out, a duration expiring, a cancel, the caster dying -- has to
	// end with nobody still carrying it. This is the one place all five meet,
	// which is the same argument `UCataclysmStrikeSkill::EndAbility` makes for
	// taking the sword out of the ground here. Issue #1182.
	StopHelpingEveryone();
	StopSharingImmunities();
	ReleaseEveryShare();
	BossesInside.Reset();
	SetOnEnemies.RemoveAll([this](const TWeakObjectPtr<UCataclysmAuraSkill>& Aura)
	{
		return !Aura.IsValid() || Aura.Get() == this;
	});
	bSetOnAnEnemy = false;
	if (SomeoneDiedHandle.IsValid())
	{
		if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
		{
			Events->OnDeath.Remove(SomeoneDiedHandle);
		}
		SomeoneDiedHandle.Reset();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility,
					  bWasCancelled);
}

// ==========================================================================
// Debuff -- Subjugate
// ==========================================================================

const TCHAR* UCataclysmDebuffSkill::DebuffTiesToNearestMetresStat = TEXT("debuff_ties_to_nearest_metres");
const TCHAR* UCataclysmDebuffSkill::DebuffSignedOnWithinMetresStat = TEXT("debuff_signed_on_within_metres");

float UCataclysmDebuffSkill::SignedOnWithinCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Death Warrant's tag set. Scaled by the area of effect, as the
	// skill's own radius is (`ScaledRadiusCm`), so an increase widens the row's circle as it widens the skill's.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(DebuffSignedOnWithinMetresStat), SkillTags, 0.0f)) * 100.0f
			* AreaOfEffectMultiplier()
		: 0.0f;
}

float UCataclysmDebuffSkill::TiesToNearestCm() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Entangle's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0.0f, Mine->StatForSkill(FName(DebuffTiesToNearestMetresStat), SkillTags, 0.0f)) * 100.0f
		: 0.0f;
}

void UCataclysmDebuffSkill::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAndBegin(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	AActor* Self = Avatar();
	if (!Self)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	EnemiesAffected = 0;
	LastDurationApplied = 0.0f;
	SpreadsLit = 0;
	WispsReleased = 0;
	CreaturesBrought = 0;

	// THE CURSE LANDS WHEN THE GESTURE REACHES ITS POINT. Issue #1133. Until
	// then it was applied in the frame the ability activated, with the body
	// still winding up.
	//
	// WHO IT TAKES IS DECIDED AT THAT MOMENT AND NOT BEFORE IT. The search below
	// is deliberately inside the wait: enemies move, and a curse that picked its
	// victim at the start of a wind-up and applied it at the end would curse
	// whoever used to be nearest.
	WhenTheSwingConnects([this]()
	{
		AActor* Caster = Avatar();
		if (!Caster)
		{
			EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
					   GetCurrentActivationInfo(), true, true);
			return;
		}

		// THE WISPS THE LAST USE HELD ARE RELEASED FIRST, at the point aimed within the range, and this use snares as
		// well, at its normal cost and cooldown (DTH-WND-P-7, Q1 and Q2). Before the search, so a wisp released now and
		// the creatures this use snares are told apart. See `UCataclysmWispBank`.
		if (UCataclysmWispBank* Bank = UCataclysmWispBank::Find(Caster); Bank && Bank->Held() > 0)
		{
			WispsReleased = Bank->ReleaseAt(AimedPointWithin(ScaledRangeCm())).Num();
		}

		// IN RANGE OF THE CASTER, ORDERED BY WHERE THE PLAYER IS POINTING. The
		// first attempt searched a small circle at the aim point, and it was
		// wrong twice over: a cursor a metre off the enemy took nobody, and with
		// no cursor at all -- an enemy casting, or a test -- the aim ran out to
		// the full 15 metres and found empty ground.
		//
		// Range bounds who can be reached, which is what Subjugate's "up to 15
		// meters" means; the cursor only decides which of those is picked. So a
		// player pointing roughly at an enemy takes that enemy, and pointing at
		// nothing takes the nearest, which is what a single-target curse should
		// do.
		//
		// IN RANGE OF WHERE THE USE IS CAST, the caster's own place unless a free start was given another: a
		// gadget's copy curses within its range of the gadget. Ruled 2026-10-14; see `CastOrigin`.
		TArray<AActor*> InRange = UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Caster, CastOrigin(), ScaledRangeCm());
		// AND NOBODY ANOTHER CAST OF ITS VOLLEY TOOK, when a gadget's volley cast it (`FCataclysmVolley`, 2026-12-21): before
		// the first is chosen and the count is given out.
		LeaveOutWhomAnotherCastStruck(InRange);

		const FVector Aim = AimPoint();
		InRange.Sort([&Aim](const AActor& A, const AActor& B)
		{
			return FVector::DistSquared(A.GetActorLocation(), Aim)
				 < FVector::DistSquared(B.GetActorLocation(), Aim);
		});

		// AND A ROW THAT STATES A RADIUS TAKES THE REST ONLY FROM WITHIN IT OF THE FIRST. Soul Snare: "up to 6 enemies
		// within 4 meters of a point up to 14 meters away"; Death Rattle the same with 5 and 12. Until this was read
		// both took their count from anywhere in Range. THE POINT IS THE FIRST ENEMY, the one in Range nearest the aim,
		// and not the aim itself: a circle at the aim took nobody when the cursor was a metre off an enemy, and with no
		// cursor at all (#1529, above). Ruled by the coordinating session on 2026-12-04, as a judgement; see
		// `docs/DECISIONS.md`. A row stating no radius, and every row taking one, is unchanged.
		// AT LEAST A ROW'S RADIUS, Death Warrant's DTH-SW-S-2 (`SignedOnWithinCm`): the larger of the two, so a row never
		// narrows a skill that states a wider one.
		const float RadiusCm = FMath::Max(ScaledRadiusCm(), SignedOnWithinCm());
		if (RadiusCm > 0.0f && InRange.Num() > 1)
		{
			const FVector First = InRange[0]->GetActorLocation();
			const float RadiusSquared = FMath::Square(RadiusCm);
			InRange.RemoveAll([&First, RadiusSquared](const AActor* Enemy)
			{
				return FVector::DistSquared(Enemy->GetActorLocation(), First) > RadiusSquared;
			});
		}

		const int32 Cap = Params.MaxTargets > 0 ? Params.MaxTargets : 1;
		if (InRange.Num() > Cap)
		{
			InRange.SetNum(Cap);
		}

		// AND EACH ENEMY TAKEN IS TIED TO THE NEAREST OTHER, WHEN A ROW SAYS SO, and that one is taken too (Entangle's
		// skill enchantment, WAR-WHP-P-3, 2026-12-18). Gathered before anything is laid, so a tied enemy carries every
		// effect the curse lays; bound after, below. See `DebuffTiesToNearestMetresStat`.
		TiesBoundLastUse.Reset();
		TArray<TPair<AActor*, AActor*>> Ties;
		const float TieCm = TiesToNearestCm();
		if (TieCm > 0.0f)
		{
			const int32 Taken = InRange.Num();
			for (int32 Index = 0; Index < Taken; ++Index)
			{
				AActor* Held = InRange[Index];
				if (!IsValid(Held))
				{
					continue;
				}
				// NEAREST FIRST, as the search answers; never one this use already took or tied, nor one another cast of its
				// volley took.
				TArray<AActor*> Near =
					UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Caster, Held->GetActorLocation(), TieCm);
				LeaveOutWhomAnotherCastStruck(Near);
				for (AActor* Other : Near)
				{
					if (IsValid(Other) && Other != Held && !UCataclysmSkillEffects::IsDead(Other) && !InRange.Contains(Other))
					{
						Ties.Emplace(Held, Other);
						InRange.Add(Other);
						break;
					}
				}
			}
		}
		const TArray<AActor*>& Targets = InRange;

		// THE DURATION COMES FROM `EffectDuration` AND USED TO COME FROM
		// `Duration`, which is a different number and one that no Debuff row in
		// the game states. The sheet split the two on 2026-09-01 -- a skill's own
		// length against the length of what it leaves behind -- and this was not
		// changed with it, so all three Debuff-shaped skills asked for a curse
		// lasting zero seconds and `ApplyTagForDuration` refused every one.
		// `AppliedEffectSeconds` reads the right key and falls back to the
		// effect's own designed duration.
		//
		// AND MORE THAN ONE EFFECT MAY BE NAMED. Anathema writes
		// `Effect=Shred, Madness`; the Wand's verb is inflicting, so a curse
		// arriving with company is the ordinary case rather than an oddity.

		// THE ENEMIES THIS USE MARKED, for a row bringing the caster's creatures to each (DEM-STF-P-1, 2026-12-18).
		TArray<AActor*> MarkedThisUse;

		DrawItsOwnEffects(ECataclysmVisualMoment::Cast, Caster->GetActorLocation(),
						  Targets.IsEmpty() ? AimedPointWithin(ScaledRangeCm()) : Targets[0]->GetActorLocation(), Caster);
		// THE CURSE, WHICH NOBODY EVADES, and not the blow some of these skills deal afterwards.
		DrawOnTheStruck(Targets, CastOrigin());

		for (AActor* Target : Targets)
		{
			// "The whisper lasts twice as long in a mind that is already
			// burning." See `CurseScaleOn`.
			const float Scale = CurseScaleOn(Target);

			if (ApplyNamedEffectsTo(Target, Scale) > 0)
			{
				// The first named effect's length, which is every skill's whole
				// answer today: no row names two effects of different durations.
				const TArray<FGameplayTag> Named = NamedEffectTags();
				LastDurationApplied =
					Named.IsEmpty() ? 0.0f
									: AppliedEffectSeconds(Named[0]) * Scale;
				++EnemiesAffected;
				MarkedThisUse.Add(Target);
				DrawItsCurseOn(Target, LongestAppliedEffectSeconds() * Scale);
				// AND ITS BURN TICKS SPLASH WHILE THE HEX LASTS, when a row says so (DEM-WND-P-6, 2026-12-21).
				if (!Named.IsEmpty())
				{
					MarkForBurnTickSplashes(Target, Named[0]);
				}
			}

			// AND THE FIRE SPREADS FROM A TARGET THAT ALREADY MET THE CONDITION.
			// Hex of Cinders: "hexing an enemy that is already burning also sets
			// alight everything within 4 meters of them."
			//
			// THE CONDITION IS ON THE TARGET AND NOT ON THE CAST. A hex laid on
			// an enemy that is not burning is a working cast that spreads
			// nothing, which is why the row states `SpreadWhen` rather than
			// `Requires`: the latter would refuse the whole skill.
			//
			// THE TARGET KEEPS ITS OWN FIRE, which is the difference between
			// this and `ConsumeRadius`. Consuming takes the burn out and spends
			// it; this leaves it burning and lights the neighbours as well.
			// Issue #1146 records the choice between the two.
			SpreadsLit += SpreadFireAround(Target);
		}

		// AND THE TIES ARE BOUND, each for the curse's own time, with no burning line. See `DebuffTiesToNearestMetresStat`.
		TMap<const AActor*, ACataclysmTether*> TieHeldBy;
		if (!Ties.IsEmpty())
		{
			const TArray<FGameplayTag> Named = NamedEffectTags();
			const float TieSeconds = Named.IsEmpty() ? 0.0f : AppliedEffectSeconds(Named[0]);
			for (const TPair<AActor*, AActor*>& Tie : Ties)
			{
				// NOTED ON ITS FIRST END, below, when it is a Support skill's curse.
				if (ACataclysmTether* Bound = ACataclysmTether::Bind(Caster, {Tie.Key, Tie.Value}, TieCm, TieSeconds,
																	 /*LineHalfWidthCm=*/0.0f, /*BoundBy=*/this))
				{
					TiesBoundLastUse.Add(Bound);
					TieHeldBy.Add(Tie.Key, Bound);
				}
			}
		}

		// A Support slot deals no damage by design, so this only lands a hit for
		// a debuff whose slot has one.
		HitTargets(Targets);

		// AND THE CURSE PASSES ON FROM THEM OVER THE NEXT SECONDS, WHEN A ROW SAYS SO (DEM-WND-S-1, 2026-12-21).
		BeginPassingOn(MarkedThisUse);
		// OR AT THE DEATH OF WHOEVER CARRIES IT (Unmaking, 2026-12-23).
		MarkToPassOnAtDeath(MarkedThisUse);
		// AND A SUPPORT SKILL'S CURSE IS NOTED ON EACH WHO CARRIES IT, so deaths in the user's aura can lengthen it after this
		// use is over (`UCataclysmAuraSkill::LengthenRunningSupport`).
		if (SkillTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Support"), /*ErrorIfNotFound=*/false)))
		{
			const TArray<FGameplayTag> Named = NamedEffectTags();
			for (AActor* Target : Targets)
			{
				UCataclysmSupportCurses::Note(Target, Caster, SkillName, Named, TieHeldBy.FindRef(Target));
			}
		}

		// AND THE CASTER'S CREATURES ARE BROUGHT TO EACH ENEMY THIS USE MARKED, for a row of `QuarryBringsCommandedStat`
		// (Quarry, DEM-STF-P-1, 2026-12-18): here, where the skill lays the mark, and never where the mark jumps on its
		// quarry's death (`UCataclysmCurseSpread`), since the sentence says "marking". Nothing with no row.
		if (!MarkedThisUse.IsEmpty() && BringsCommandedWithRows())
		{
			for (const AActor* Marked : MarkedThisUse)
			{
				CreaturesBrought += BringCommandedTo(Marked);
			}
		}

		// AND THE ZONE A ROW GIVES A CURSE THAT STATES NO GROUND, UNDER EACH TARGET IT WAS LAID ON: "your spells
		// leave a persistent AOE zone at the impact point". Ruled 2026-10-06. One zone under
		// each target: a row taking several, Soul Snare or Death Rattle, leaves several. Nothing for a character with no row.
		for (const AActor* Target : Targets)
		{
			if (Target)
			{
				LeaveRowZoneAt(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, Target->GetActorLocation());
			}
		}

		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(),
				   GetCurrentActivationInfo(), true, false);
	});
}

const TCHAR* UCataclysmDebuffSkill::DebuffPassesToMoreEnemiesStat = TEXT("debuff_passes_to_more_enemies");

int32 UCataclysmDebuffSkill::PassesToMoreEnemies() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Whisper of Madness's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine
		? FMath::Max(0, FMath::RoundToInt(Mine->StatForSkill(FName(DebuffPassesToMoreEnemiesStat), SkillTags, 0.0f)))
		: 0;
}

const TCHAR* UCataclysmDebuffSkill::DebuffBurnTicksSplashPercentStat = TEXT("debuff_burn_ticks_splash_percent");

float UCataclysmDebuffSkill::BurnTickSplashPercent() const
{
	return BurnTickSplashPercentOf(Avatar(), SkillTags);
}

float UCataclysmDebuffSkill::BurnTickSplashPercentOf(const AActor* Hexer, const FGameplayTagContainer& HexTags)
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Hex of Cinders' tag set. NEVER BELOW NOUGHT. ASKED OF THE HEXER'S
	// ABILITY SYSTEM, because a tick asks it long after the use has ended, when the skill itself may have gone.
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Hexer));
	return Theirs ? FMath::Max(0.0f, Theirs->StatForSkill(FName(DebuffBurnTicksSplashPercentStat), HexTags, 0.0f)) : 0.0f;
}

void UCataclysmDebuffSkill::MarkForBurnTickSplashes(AActor* Target, const FGameplayTag& HexTag)
{
	if (BurnTickSplashPercent() <= 0.0f)
	{
		return;
	}
	if (UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target)))
	{
		UCataclysmAbilitySystemComponent::FSplashingHex Hex;
		Hex.Hexer = Avatar();
		Hex.Skill = this;
		Hex.SkillTags = SkillTags;
		Hex.SkillRow = UCataclysmSkillLevels::RowThatLevels(this);
		Hex.HexTag = HexTag;
		Hex.WithinCm = FCataclysmRowAreas::GrownCm(FName(DebuffBurnTicksSplashPercentStat), BurnTickSplashWithinCm, *this);
		Theirs->NoteHexThatSplashesBurnTicks(Hex);
	}
}

void UCataclysmDebuffSkill::CarryTheSplashTo(const AActor* From, AActor* To, const FGameplayTag& Curse)
{
	const UCataclysmAbilitySystemComponent* Carrying =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(From));
	UCataclysmAbilitySystemComponent* Receiving =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(To));
	const UCataclysmAbilitySystemComponent::FSplashingHex* Hex =
		Carrying && Receiving && Carrying != Receiving ? Carrying->HexThatSplashesBurnTicks() : nullptr;
	// ONLY THE CURSE THE HEX IS: a Cripple copied from the same enemy is no hex. The copy's own time is read as it is noted.
	if (Hex && Hex->HexTag == Curse)
	{
		Receiving->NoteHexThatSplashesBurnTicks(*Hex);
	}
}

int32 UCataclysmDebuffSkill::SplashABurnTick(AActor* Carrier, float Took)
{
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Carrier));
	const UCataclysmAbilitySystemComponent::FSplashingHex* Holding =
		Theirs && Took > 0.0f ? Theirs->HexThatSplashesBurnTicks() : nullptr;
	if (!Holding)
	{
		return 0;
	}
	// A COPY OF THE RECORD, since what a splash sets off may lay another hex on this enemy before the last blow is dealt.
	const UCataclysmAbilitySystemComponent::FSplashingHex Hex = *Holding;
	AActor* Hexer = Hex.Hexer.Get();
	const float Splash = Hexer ? Took * BurnTickSplashPercentOf(Hexer, Hex.SkillTags) / 100.0f : 0.0f;
	if (Splash <= 0.0f || UCataclysmSkillEffects::IsDead(Hexer))
	{
		return 0;
	}

	// DAMAGE OVER TIME, AS THE TICK IT IS PART OF IS, so nothing that answers a hit answers it: not a block, not
	// retaliation, not a first-hit row. It carries no tag of its own, so it is no burn tick. NO MODIFIER OF THE HEXER'S IS
	// APPLIED: the tick was priced with whatever its own caster had, and a share of what it took is what the sentence gives.
	FCataclysmHitDelivery Delivery;
	Delivery.bIsArea = true;
	Delivery.bIsDamageOverTime = true;
	Delivery.bCannotBeRetaliatedAgainst = true;
	Delivery.bCannotCriticallyStrike = true;
	Delivery.bCarriesNoWeaponSubType = true;
	Delivery.bCannotLeech = true;
	Delivery.bCarriesNoAilmentChance = true;
	Delivery.Skill = Hex.Skill;
	// AND THE HEX EARNS WHAT ITS SPLASH TAKES, as a zone's sweep earns for the skill that laid it, AND A KILL CARRIES ITS
	// TAGS WHEN THE SKILL HAS GONE, as a zone's does (issue #2683).
	Delivery.SkillRowToCredit = Hex.SkillRow;
	if (!Hex.Skill.IsValid() && !Hex.SkillTags.IsEmpty())
	{
		Delivery.SkillTagsWithNoSkill = &Hex.SkillTags;
	}

	int32 Splashed = 0;
	for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(Carrier->GetWorld(), Hexer, Carrier->GetActorLocation(),
																 Hex.WithinCm))
	{
		// NOT THE ENEMY THE TICK WAS ON, which took the whole of it. ASKED AGAIN WHETHER IT LIVES: an earlier splash of this
		// tick may have killed it through a chain.
		if (Near == Carrier || !IsValid(Near) || UCataclysmSkillEffects::IsDead(Near))
		{
			continue;
		}
		const FVector Stood = Near->GetActorLocation();
		if (UCataclysmSkillEffects::ApplyDirectDamage(Hexer, Near, Splash, Delivery))
		{
			++Splashed;
			// THE NEAREST ONES, as the search answers. By the row and not by the skill, which may have gone.
			if (Splashed <= CataclysmSkillVisualRows::StruckAtOnce)
			{
				FCataclysmVisualPlace Place;
				Place.At = Carrier->GetActorLocation();
				Place.Toward = Stood;
				Place.Body = Near;
				FCataclysmSkillVisuals::Play(Hexer, Hex.SkillRow, ECataclysmVisualMoment::Splashes,
											 UCataclysmDamageCalculation::DamageTypeFromTags(Hex.SkillTags), Place);
			}
		}
	}
	return Splashed;
}

float UCataclysmDebuffSkill::CurseScaleOn(const AActor* Target)
{
	// READ OFF THE TARGET'S OWN TAGS, so any source of burn counts and not only this character's.
	return UCataclysmSkillEffects::HasTag(Target, UCataclysmSkillEffects::BurnTag()) ? 2.0f : 1.0f;
}

const TCHAR* UCataclysmDebuffSkill::CursePassesOnWithinMetresStat = TEXT("curse_passes_on_within_metres");
const TCHAR* UCataclysmDebuffSkill::CursePassesOnSecondsStat = TEXT("curse_passes_on_seconds");

void UCataclysmDebuffSkill::MarkToPassOnAtDeath(const TArray<AActor*>& Marked) const
{
	FCataclysmCurseOfASkill Curse;
	Curse.WithinCm = FromWornRows(CursePassesOnWithinMetresStat) * 100.0f;
	Curse.Seconds = FromWornRows(CursePassesOnSecondsStat);
	Curse.Lays = NamedEffectTags();
	if (Curse.WithinCm <= 0.0f || Curse.Seconds <= 0.0f || Curse.Lays.IsEmpty())
	{
		return;
	}
	Curse.Caster = Avatar();
	Curse.SkillName = SkillName;
	Curse.DamageType = DamageTypeName();
	Curse.Magnitude = Params.EffectMagnitude;
	Curse.DamageTakenPercent = Params.DamageTakenIncreasedSeconds > 0.0f ? Params.DamageTakenIncreasedPercent : 0.0f;
	for (AActor* Each : Marked)
	{
		// FOR AS LONG AS THE CURSE ITSELF LASTS THERE, the user's debuff duration and the enemy's own stat included.
		UCataclysmCursePassedOn::MarkOn(Each, Curse,
			UCataclysmSkillEffects::SecondsLaidOn(Curse.Caster.Get(), Each, Curse.Lays[0],
												  AppliedEffectSeconds(Curse.Lays[0]) * CurseScaleOn(Each)));
	}
}

void UCataclysmDebuffSkill::BeginPassingOn(const TArray<AActor*>& Marked)
{
	PassedOnTo.Reset();
	const int32 More = PassesToMoreEnemies();
	AActor* Caster = Avatar();
	UWorld* World = GetWorld();
	if (More <= 0 || Marked.IsEmpty() || !Caster || !World)
	{
		return;
	}

	// ITS BEATS ARE TIMED ON THE CASTER AND NOT ON THIS SKILL: the engine clears a skill's own timers when its use ends,
	// which a curse's does at once. EACH USE KEEPS ITS OWN RECORD, so a second whisper does not cut the first one short.
	// AND WHAT IT LAYS, BY VALUE, since the skill may be gone by the first beat (see `FPassingOn`).
	const TSharedRef<FPassingOn> Passing = MakeShared<FPassingOn>();
	Passing->Left = More;
	for (AActor* One : Marked)
	{
		Passing->Taken.Add(One);
	}
	Passing->Caster = Caster;
	Passing->Magnitude = Params.EffectMagnitude;
	Passing->DamageType = DamageTypeName();
	Passing->SkillName = SkillName;
	Passing->Skill = this;
	for (const FGameplayTag& Named : NamedEffectTags())
	{
		const float Seconds = AppliedEffectSeconds(Named);
		if (Seconds > 0.0f)
		{
			Passing->Lays.Emplace(Named, Seconds);
		}
	}
	const TWeakObjectPtr<UWorld> In(World);
	World->GetTimerManager().SetTimer(
		Passing->Timer, FTimerDelegate::CreateWeakLambda(Caster, [In, Passing]()
		{
			if (PassItOnOnce(*Passing))
			{
				return;
			}
			// OVER. BY A COPY OF THE HANDLE: clearing the timer destroys this very lambda.
			if (UWorld* Where = In.Get())
			{
				FTimerHandle Timer = Passing->Timer;
				Where->GetTimerManager().ClearTimer(Timer);
			}
		}),
		PassesOnEverySeconds, /*bLoop=*/true);
}

bool UCataclysmDebuffSkill::PassItOnOnce(FPassingOn& Passing)
{
	AActor* Caster = Passing.Caster.Get();
	if (!Caster || Passing.Left <= 0)
	{
		return false;
	}

	const FCataclysmMadnessCause Because(UCataclysmSkillLevels::RowThatLevels(Passing.Skill.Get()));
	// ONE STILL CARRYING THE CURSE, the last taken first, so it goes on through the pack rather than round the first.
	bool bAnybodyCarriesIt = false;
	for (int32 Index = Passing.Taken.Num() - 1; Index >= 0; --Index)
	{
		AActor* From = Passing.Taken[Index].Get();
		if (!IsValid(From) || UCataclysmSkillEffects::IsDead(From)
			|| !Passing.Lays.ContainsByPredicate([From](const TPair<FGameplayTag, float>& Each)
				{ return UCataclysmSkillEffects::HasTag(From, Each.Key); }))
		{
			continue;
		}
		bAnybodyCarriesIt = true;

		// NEAREST FIRST, as the search answers; never one this use already took.
		for (AActor* Next : UCataclysmTargeting::FindEnemiesInSphere(Caster->GetWorld(), Caster, From->GetActorLocation(),
																	 PassesOnWithinCm))
		{
			if (!IsValid(Next) || UCataclysmSkillEffects::IsDead(Next) || Passing.Taken.Contains(Next))
			{
				continue;
			}
			const float Scale = CurseScaleOn(Next);
			bool bLaid = false;
			float Longest = 0.0f;
			for (const TPair<FGameplayTag, float>& Each : Passing.Lays)
			{
				Longest = FMath::Max(Longest, Each.Value * Scale);
				bLaid |= UCataclysmSkillEffects::ApplyNamedEffect(Caster, Next, Each.Key, Each.Value * Scale,
																  Passing.Magnitude, Passing.DamageType);
			}
			if (!bLaid)
			{
				continue;
			}
			Passing.Taken.Add(Next);
			if (UCataclysmDebuffSkill* Cursing = Passing.Skill.Get())
			{
				Cursing->PassedOnTo.Add(Next);
				Cursing->DrawItsCurseOn(Next, Longest);
				Cursing->DrawItsOwnEffects(ECataclysmVisualMoment::HandedOn, From->GetActorLocation(), Next->GetActorLocation(), Next);
			}
			--Passing.Left;
			UE_LOG(LogCataclysm, Verbose, TEXT("'%s' passed from %s to %s; %d more."), *Passing.SkillName,
				   *GetNameSafe(From), *GetNameSafe(Next), Passing.Left);
			return Passing.Left > 0;
		}
	}
	return bAnybodyCarriesIt;
}

const TCHAR* UCataclysmDebuffSkill::QuarryBringsCommandedStat = TEXT("quarry_brings_commanded");

bool UCataclysmDebuffSkill::BringsCommandedWithRows() const
{
	// ASKED WITH THE SKILL'S OWN TAGS: the row names Quarry's tag set.
	const UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	return Mine && Mine->StatForSkill(FName(QuarryBringsCommandedStat), SkillTags, 0.0f) > 0.0f;
}

int32 UCataclysmDebuffSkill::BringCommandedTo(const AActor* Marked)
{
	const AActor* Self = Avatar();
	UWorld* World = GetWorld();
	if (!Self || !World || !IsValid(Marked))
	{
		return 0;
	}
	// "EVERY CREATURE YOU COMMAND", at any distance: the sentence states none.
	const TArray<AActor*> Army = UCataclysmCommand::ThingsCommandedBy(Self);
	if (Army.IsEmpty())
	{
		return 0;
	}

	// SPREAD EVENLY ROUND THE MARK, THE FIRST ON THE SIDE TOWARD THE CASTER, on a ring `BroughtRingCm` out from the
	// enemy's edge. A judgement of the building session for the order; the ring is the proposal's.
	const FVector Centre = Marked->GetActorLocation();
	FVector Toward = Self->GetActorLocation() - Centre;
	Toward.Z = 0.0f;
	Toward = Toward.IsNearlyZero() ? Marked->GetActorForwardVector().GetSafeNormal2D() : Toward.GetSafeNormal();
	const UPrimitiveComponent* MarkedBody = Cast<UPrimitiveComponent>(Marked->GetRootComponent());
	const double MarkedHalf = MarkedBody ? MarkedBody->GetCollisionShape().GetExtent().Z : 0.0;
	const float RingCm = UCataclysmTargeting::BodyRadiusOf(Marked) + BroughtRingCm;
	const float Step = 360.0f / Army.Num();

	int32 Brought = 0;
	for (int32 Index = 0; Index < Army.Num(); ++Index)
	{
		AActor* Creature = Army[Index];
		if (!IsValid(Creature))
		{
			continue;
		}
		// ITS FEET AT THE MARKED ENEMY'S FLOOR, as Grave Return's carry puts a body (`CarryEnemiesTo`). THE NEAREST FREE
		// PLACE TO ITS POINT, which `FindTeleportSpot` gives unchanged when the point is free, so no creature is put inside
		// a body or a wall; one with no free place within `BroughtMostOffTheRingCm` of its point stays where it is.
		const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Creature->GetRootComponent());
		const double Half = Body ? Body->GetCollisionShape().GetExtent().Z : 0.0;
		const FVector OnTheRing = Centre + Toward.RotateAngleAxis(Step * Index, FVector::UpVector) * RingCm;
		const FVector Asked(OnTheRing.X, OnTheRing.Y, Centre.Z - MarkedHalf + Half);
		FVector Spot = Asked;
		if (!World->FindTeleportSpot(Creature, Spot, Creature->GetActorRotation())
			|| FVector::Dist2D(Spot, Asked) > BroughtMostOffTheRingCm)
		{
			continue;
		}
		const FVector Was = Creature->GetActorLocation();
		Creature->TeleportTo(Spot, Creature->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(Creature, Was);
		if (++Brought <= CataclysmSkillVisualRows::StruckAtOnce)
		{
			const FVector Is = Creature->GetActorLocation();
			DrawItsOwnEffects(ECataclysmVisualMoment::Leave, Was, Is, Creature);
			DrawItsOwnEffects(ECataclysmVisualMoment::Arrive, Is, Marked->GetActorLocation(), Creature);
		}
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("'%s' brought %d of %d creatures to %s."), *SkillName, Brought, Army.Num(),
		   *GetNameSafe(Marked));
	return Brought;
}
