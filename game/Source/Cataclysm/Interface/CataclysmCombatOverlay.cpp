// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCombatOverlay.h"
#include "AbilitySystem/CataclysmNamedTag.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmSarcophagusCharacter.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Character/CataclysmCryptSkeletonCharacter.h"
#include "Character/CataclysmGraveRisenCharacter.h"
#include "Interface/CataclysmHUD.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
// For asking whether this character can move Fervour at all. Issue #954.
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmRisenImps.h"
#include "AbilitySystem/CataclysmSecondSelf.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmVoidAura.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFunerealProcession.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "Character/CataclysmBeaconCharacter.h"
#include "Character/CataclysmBloomCharacter.h"
#include "Character/CataclysmChorusSourceCharacter.h"
#include "Character/CataclysmSpireCharacter.h"
#include "Character/CataclysmVeinCharacter.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Character/CataclysmSarcophagusCharacter.h"
#include "Character/CataclysmPortalCharacter.h"
#include "Character/CataclysmCarcassCharacter.h"
#include "Character/CataclysmQuarantineCharacter.h"
#include "Character/CataclysmInfectionBloomCharacter.h"
#include "Character/CataclysmRiftCharacter.h"
// For "Altar" under a Rift's altar. Issue #51 slice B1.
#include "Character/CataclysmRiftAltarCharacter.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
// For the words Death's enemy modifiers put on the status line. 2026-11-24.
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Character/CataclysmBonePyreCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Player/CataclysmPlayerState.h"
#include "Components/CapsuleComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	/**
	 * Whether a player commands this creature: a thrall. A rule's label names what that rule made the creature, and a
	 * thrall the player took has left the rule. Issue #1202, ruled 2026-09-30; the question
	 * `DungeonGameModeIsAPlayersFollower` asks in the game mode.
	 */
	bool OverlayIsAPlayersFollower(const AActor* Actor)
	{
		return Cast<ACataclysmPlayerCharacter>(UCataclysmCommand::CommanderOf(Actor)) != nullptr;
	}
}

// ---------------------------------------------------------------------------
// The colours, as six-digit sRGB hex so they can be read straight against
// section XIII of docs/Cataclysm_GDD_v2.md, which lists every colour in the
// game the same way. The leading hash is dropped because FColor::FromHex is
// what parses these, matching ACataclysmTelegraphMarker::DesignedRingHex and
// the rest of that class's constants. The reasoning for each colour is on its
// declaration in the header.
// ---------------------------------------------------------------------------

const TCHAR* UCataclysmCombatOverlay::BarBackingHex = TEXT("0A0F12");
const TCHAR* UCataclysmCombatOverlay::HealthFillHex = TEXT("C0392B");
const TCHAR* UCataclysmCombatOverlay::FollowerHealthFillHex = TEXT("3FA34D");
const TCHAR* UCataclysmCombatOverlay::HealthReservedHex = TEXT("4A1712");
const TCHAR* UCataclysmCombatOverlay::HealthOwedHex = TEXT("7A4A40");
const TCHAR* UCataclysmCombatOverlay::ShieldFillHex = TEXT("4FA3E3");
const TCHAR* UCataclysmCombatOverlay::TemporaryAbsorbFillHex = TEXT("E8D9A0");
const TCHAR* UCataclysmCombatOverlay::ManaFillHex = TEXT("2E4FC0");
const TCHAR* UCataclysmCombatOverlay::ManaReservedHex = TEXT("141F4A");
const TCHAR* UCataclysmCombatOverlay::FervourFillHex = TEXT("C7398D");
const TCHAR* UCataclysmCombatOverlay::ReservedFervourHex = TEXT("5E1C43");
const TCHAR* UCataclysmCombatOverlay::ReachedHealthHex = TEXT("F5F0EA");
const TCHAR* UCataclysmCombatOverlay::AbsorbedHex = TEXT("4FA3E3");
const TCHAR* UCataclysmCombatOverlay::NothingThroughHex = TEXT("8C9196");
const TCHAR* UCataclysmCombatOverlay::CriticalStrikeHex = TEXT("FFA31F");
const TCHAR* UCataclysmCombatOverlay::RarityNameHex = TEXT("F5F0EA");

namespace
{
	/**
	 * Whether floating damage numbers are drawn.
	 *
	 * ON BY DEFAULT, which is a decision rather than a convenience. Diablo 4 and
	 * Last Epoch both ship damage numbers with a switch; Path of Exile 1 and 2
	 * have never had them at all. This project follows the majority and keeps
	 * the switch, because the whole reason the feature exists is to settle
	 * combat figures by playing them, and that is easier when they are there
	 * without being asked for.
	 */
	TAutoConsoleVariable<int32> CVarShowDamageNumbers(
		TEXT("Cataclysm.Overlay.DamageNumbers"),
		1,
		TEXT("Whether a floating number is drawn where a blow lands. 1 draws "
			 "them, 0 does not. A number appears for an evaded hit and for one "
			 "armour and resistance took to nothing, which the impact particle "
			 "deliberately does not."),
		ECVF_Default);

	/**
	 * Whether a bar is drawn over a damaged creature.
	 *
	 * IT ONLY EVER DRAWS OVER SOMETHING ALREADY HURT, whatever this is set to.
	 * See UCataclysmCombatOverlay::ShouldShowBarFor.
	 */
	TAutoConsoleVariable<int32> CVarShowOverheadBars(
		TEXT("Cataclysm.Overlay.OverheadBars"),
		1,
		TEXT("Whether a health bar is drawn over creatures. 1 draws them, 0 "
			 "does not. Nothing is ever drawn over an undamaged creature or a "
			 "dead one, whatever this is set to."),
		ECVF_Default);

	/**
	 * Whether an enemy's rarity is said over its head.
	 *
	 * SEPARATE FROM THE BAR'S TOGGLE, because the two answer different
	 * questions. A bar says how a fight is going; a rarity says whether to
	 * start one, which is why it appears before anything has been hit.
	 */
	TAutoConsoleVariable<int32> CVarShowRarityNames(
		TEXT("Cataclysm.Overlay.RarityNames"),
		1,
		TEXT("Whether an enemy's rarity is drawn over it. 1 draws it, 0 does "
			 "not. Nothing is ever drawn over a Common enemy or a dead one, "
			 "whatever this is set to."),
		ECVF_Default);

	/** Whether the player's own health is drawn on the frame. */
	TAutoConsoleVariable<int32> CVarShowPlayerVitals(
		TEXT("Cataclysm.Overlay.PlayerVitals"),
		1,
		TEXT("Whether the player's own health, and its energy shield when it "
			 "has one, are drawn in the corner of the screen. 1 draws them, 0 "
			 "does not."),
		ECVF_Default);

	/** The vital attribute set on any actor that has one. Null when it has not. */
	const UCataclysmVitalAttributeSet* VitalsSetOf(const AActor* Actor)
	{
		// THROUGH THE INTERFACE RATHER THAN THROUGH A CAST, so this works for a
		// player, whose ability system lives on its player state, and for an
		// enemy, whose lives on its pawn, without knowing which it is holding.
		const UAbilitySystemComponent* AbilitySystem =
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
		return AbilitySystem
			? AbilitySystem->GetSet<UCataclysmVitalAttributeSet>()
			: nullptr;
	}
}

const TCHAR* UCataclysmCombatOverlay::HealthFillHexFor(const AActor* Creature,
														const AActor* LocalPlayerPawn)
{
	// THE LOCAL PLAYER'S AND NOBODY ELSE'S. With no local pawn, nothing is anybody's here, and the player's own pawn is
	// not its own follower.
	if (!Creature || !LocalPlayerPawn || Creature == LocalPlayerPawn)
	{
		return HealthFillHex;
	}

	// THE PLAYER AT THE TOP OF ITS CHAIN OF COMMAND, NOT ONLY ONE STEP UP. Issue #2867, from the owner's playtest of
	// 2026-11-23: "The Gatekeeper's minions when subjugated appear with red healthbars, making it seem like they're
	// enemies." A taken Gatekeeper's Imps follow the Gatekeeper, ruled for issue #2791, so `CommanderOf` answers the
	// Gatekeeper and this asked only that: every Imp it called on the player's side wore the enemy red. A creature at the
	// top of a chain that is somebody else stays red, as another commander's thrall always was.
	if (const AActor* Top = UCataclysmCommand::TopCommanderOf(Creature))
	{
		return Top == LocalPlayerPawn ? FollowerHealthFillHex : HealthFillHex;
	}

	// AND ONE THAT ANSWERS TO NOBODY STILL HERE IS THE PLAYER'S WHEN IT IS ON THE PLAYER'S SIDE. A judgement of issue
	// #2867: a taken Gatekeeper's Imps stay on its commander's side after it dies, until they are killed (#2791), and once
	// its body is gone their chain stops at nobody, so the side is the only thing left that says whose they are. Every
	// ordinary creature answers to nobody and is on the Monsters side, so it stays red. Madness changes whom a creature
	// attacks and not whose it is, so it is not read: `UCataclysmTeams::ShareSideIgnoringMadness`.
	return UCataclysmTeams::ShareSideIgnoringMadness(Creature, LocalPlayerPawn)
		? FollowerHealthFillHex
		: HealthFillHex;
}

FLinearColor UCataclysmCombatOverlay::ColourFromHex(const TCHAR* Hex)
{
	// FColor::FromHex DOES NOT REPORT BAD INPUT, it returns something, so these
	// are compile-time constants in this file rather than anything a person can
	// type. The telegraph's live colour overrides are the place that has to
	// defend against a typo, and it does; nothing here reads a console variable.
	return FLinearColor(FColor::FromHex(FString(Hex)));
}

bool UCataclysmCombatOverlay::DamageNumbersEnabled()
{
	return CVarShowDamageNumbers.GetValueOnAnyThread() != 0;
}

bool UCataclysmCombatOverlay::OverheadBarsEnabled()
{
	return CVarShowOverheadBars.GetValueOnAnyThread() != 0;
}

bool UCataclysmCombatOverlay::PlayerVitalsEnabled()
{
	return CVarShowPlayerVitals.GetValueOnAnyThread() != 0;
}

bool UCataclysmCombatOverlay::ShouldShowNumberFor(
	const FCataclysmIncomingHit& Hit, const FCataclysmDamageResult& Outcome,
	float HealthRemaining)
{
	// A KILLING BLOW LEAVES HEALTH AT ZERO AND MUST STILL BE DRAWN, which is
	// why this asks both questions rather than only the first. What is refused
	// is a hit that arrived at something already dead and therefore did
	// nothing: a burn still ticking on a corpse, or a second blow landing in
	// the same second as the one that killed it.
	const bool bTargetWasAlreadyDown = HealthRemaining <= 0.0f
		&& Outcome.DealtToHealth <= 0.0f;

	return !bTargetWasAlreadyDown;
}

int32 UCataclysmCombatOverlay::FigureFor(float Amount)
{
	if (Amount <= 0.0f)
	{
		return 0;
	}

	// FMath::RoundToInt IS FloorToInt(F + 0.5f), so it answers 0 for anything
	// below half a point of damage. The floor of 1 is what stops that reading as
	// "the defence stopped everything" when the truth is the opposite.
	return FMath::Max(1, FMath::RoundToInt(Amount));
}

FString UCataclysmCombatOverlay::TextFor(const FCataclysmDamageResult& Outcome)
{
	if (Outcome.bEvaded)
	{
		return TEXT("Evaded");
	}

	// A BLOW THE STRUCK CHARACTER REFUSED AS IMMUNE TO ITS ATTACKER SAYS SO, in the words the status line under
	// that character uses. Ruled 2026-10-12. Until then it printed "0", which means the defences stopped the blow.
	// After "Evaded", because a blow that missed did not reach the refusal as a hit.
	if (Outcome.bRefusedByImmunityToAttacker)
	{
		return TEXT("Immune to you");
	}

	// ROUNDED, BUT NEVER ROUNDED AWAY. See FigureFor: any damage at all prints
	// at least 1, because "0" already means the defence stopped the whole blow.
	const int32 ToHealth = FigureFor(Outcome.DealtToHealth);
	// THE TEMPORARY ABSORB IS COUNTED WITH THE SHIELD'S FIGURE HERE AND NOWHERE
	// ELSE. A judgement by the writing session: a damage number has one bracket
	// for what was absorbed, and a blow the absorb took whole would otherwise
	// print "0", which means the defences stopped it.
	const int32 ToShield =
		FigureFor(Outcome.AbsorbedByShield + Outcome.AbsorbedByTemporary);
	const int32 ToMana = FigureFor(Outcome.AbsorbedByMana);

	if (ToHealth > 0)
	{
		// BOTH FIGURES WHEN A SHIELD TOOK SOME OF IT, health first, because
		// health is the one that matters and a shield stripping is secondary.
		//
		// THIS PAIR IS ALSO WHAT PAYS FOR THE CRITICAL STRIKE COLOUR. Colour no
		// longer separates a hit that reached health from one a shield absorbed
		// when the hit was a critical strike, because the colour says it was
		// one. These two figures still separate them.
		return ToShield > 0
			? FString::Printf(TEXT("%d (+%d)"), ToHealth, ToShield)
			: FString::Printf(TEXT("%d"), ToHealth);
	}

	if (ToShield > 0)
	{
		return FString::Printf(TEXT("%d"), ToShield);
	}

	if (ToMana > 0)
	{
		return FString::Printf(TEXT("%d"), ToMana);
	}

	// A BLOCK THAT LEFT NOTHING SAYS SO IN A WORD. A block removes half the
	// hit, so a blocked blow usually still lands something and takes the branch
	// above; this is the case where half of a small hit was already nothing.
	if (Outcome.bBlocked)
	{
		return TEXT("Blocked");
	}

	// NOTHING GOT THROUGH AND IT WAS NOT DODGED OR BLOCKED, so armour,
	// resistance and flat reduction between them took the whole hit. That is
	// exactly the case issues #483 and #644 are about, and a zero on screen is
	// the only way to see it happening while playing.
	return TEXT("0");
}

FLinearColor UCataclysmCombatOverlay::ColourFor(
	const FCataclysmDamageResult& Outcome)
{
	// A CRITICAL STRIKE FIRST, AHEAD OF WHERE THE DAMAGE WENT. Colour said only
	// where the damage went until issue #668, and a critical strike was marked
	// by size and an exclamation mark instead. The project owner played that and
	// could not tell one from an ordinary hit, so colour took the job.
	//
	// IT ASKS ShowsCriticalStrike RATHER THAN Outcome.bWasCritical, which is what
	// keeps this branch from swallowing the grey. A critical strike is rolled
	// before block, armour and resistance, so a well-defended target can stop one
	// dead -- and an orange "0" would say the opposite of what happened. The size
	// asks the same question, so the two cannot disagree.
	if (ShowsCriticalStrike(Outcome))
	{
		return ColourFromHex(CriticalStrikeHex);
	}

	if (Outcome.DealtToHealth > 0.0f)
	{
		return ColourFromHex(ReachedHealthHex);
	}

	if (Outcome.AbsorbedByShield > 0.0f || Outcome.AbsorbedByMana > 0.0f
		|| Outcome.AbsorbedByTemporary > 0.0f)
	{
		return ColourFromHex(AbsorbedHex);
	}

	// Evaded, blocked to nothing, or wholly mitigated. The text says which.
	return ColourFromHex(NothingThroughHex);
}

bool UCataclysmCombatOverlay::ShowsCriticalStrike(
	const FCataclysmDamageResult& Outcome)
{
	// THE SAME THREE FIGURES ColourFor ASKS ABOUT, in the same form, so a number
	// cannot be drawn large and marked while its colour says nothing arrived.
	return Outcome.bWasCritical
		&& (Outcome.DealtToHealth > 0.0f || Outcome.AbsorbedByShield > 0.0f
			|| Outcome.AbsorbedByMana > 0.0f || Outcome.AbsorbedByTemporary > 0.0f);
}

float UCataclysmCombatOverlay::ScaleFor(const FCataclysmIncomingHit& Hit,
										const FCataclysmDamageResult& Outcome)
{
	// A TICK IS NOT A BLOW, and the size is what says so. The impact particle
	// solves the same problem by refusing to draw for a tick at all -- issue
	// #563 measured one attack producing seven bursts in five seconds, five of
	// them burn ticks. A number is cheap enough to draw for every tick, which is
	// what the genre does, but it should not shout as loudly as the strike that
	// started the burn.
	float Scale = Hit.bIsDamageOverTime ? DamageOverTimeScale : 1.0f;

	// AND A CRITICAL STRIKE IS LOUDER THAN A BLOW, which is the whole point of
	// marking one. MULTIPLIED RATHER THAN ASSIGNED, so the tick rule above still
	// holds if the two ever meet. They cannot today: a damage over time tick can
	// never critically strike.
	if (ShowsCriticalStrike(Outcome))
	{
		Scale *= CriticalStrikeScale;
	}

	return Scale;
}

bool UCataclysmCombatOverlay::ShouldShowBarFor(float Health, float MaxHealth,
											   float Shield, float MaxShield)
{
	if (MaxHealth <= 0.0f || Health <= 0.0f)
	{
		return false;
	}
	return Health < MaxHealth || (MaxShield > 0.0f && Shield < MaxShield);
}

bool UCataclysmCombatOverlay::ShouldShowBarFor(float Health, float MaxHealth,
											   float Shield, float MaxShield,
											   bool bRaisedByTheFight)
{
	if (bRaisedByTheFight)
	{
		return MaxHealth > 0.0f && Health > 0.0f;
	}
	return ShouldShowBarFor(Health, MaxHealth, Shield, MaxShield);
}

bool UCataclysmCombatOverlay::ShouldShowBarFor(float Health, float MaxHealth)
{
	if (MaxHealth <= 0.0f)
	{
		return false;
	}

	// A CORPSE GETS NOTHING. An enemy destroys itself on the tick AFTER it
	// dies, because ACataclysmEnemyCharacter::HandleDeath runs inside the
	// gameplay effect callback that dealt the killing blow, so without this an
	// empty bar flashes for one frame at the end of every fight.
	if (Health <= 0.0f)
	{
		return false;
	}

	// AND NOTHING OVER SOMETHING UNHURT. The project owner's decision, and what
	// Path of Exile does even with its own enemy life bar setting enabled.
	return Health < MaxHealth;
}

bool UCataclysmCombatOverlay::RarityNamesEnabled()
{
	return CVarShowRarityNames.GetValueOnAnyThread() != 0;
}

bool UCataclysmCombatOverlay::ShouldShowRarityNameFor(int32 RarityStep,
													  float Health,
													  float MaxHealth)
{
	// A COMMON CREATURE IS NOT MARKED. See the header: marking every creature
	// would mark none of them.
	if (RarityStep < LowestMarkedRarityStep)
	{
		return false;
	}

	if (MaxHealth <= 0.0f)
	{
		return false;
	}

	// A CORPSE GETS NOTHING, the same rule and the same reason ShouldShowBarFor
	// gives: an enemy destroys itself on the tick AFTER it dies.
	if (Health <= 0.0f)
	{
		return false;
	}

	// AND NOTHING ELSE IS ASKED. Unlike a health bar, this does NOT wait for the
	// creature to be hurt. A rarity that only appeared once the fight had
	// started would tell the player what they had already found out.
	return true;
}

FString UCataclysmCombatOverlay::PoolTextFor(float Current, float Maximum)
{
	if (Maximum <= 0.0f)
	{
		return FString();
	}

	// A POOL THAT IS NOT EMPTY NEVER READS ZERO. See the header: a character
	// on 0.3 health is alive, and rounding alone would print "0" for them.
	const int32 Left = Current > 0.0f
		? FMath::Max(1, FMath::RoundToInt(Current))
		: 0;

	return FString::Printf(TEXT("%d / %d"), Left,
						   FMath::RoundToInt(Maximum));
}

FString UCataclysmCombatOverlay::CountsAsTextFor(float Current, float Counted)
{
	// The rule of `PoolTextFor`: what is above nought never reads nought. Two figures that read the same say nothing.
	const auto Figure = [](float Value) { return Value > 0.0f ? FMath::Max(1, FMath::RoundToInt(Value)) : 0; };
	return Counted < 0.0f || Figure(Counted) == Figure(Current)
		? FString()
		: FString::Printf(TEXT(", counts as %d"), Figure(Counted));
}

float UCataclysmCombatOverlay::BarFractionFor(float Current, float Maximum)
{
	if (Maximum <= 0.0f)
	{
		return 0.0f;
	}

	return FMath::Clamp(Current / Maximum, 0.0f, 1.0f);
}

bool UCataclysmCombatOverlay::DrawsNoHealthBar(const AActor* Actor)
{
	if (const ACataclysmHeadstoneCharacter* Stone = Cast<ACataclysmHeadstoneCharacter>(Actor))
	{
		return !Stone->IsActive();
	}
	// NOR DOES A FLOWER THAT SENT ITS LAST WAVE, which nobody can strike any more.
	const ACataclysmFloorSourceCharacter* Source = Cast<ACataclysmFloorSourceCharacter>(Actor);
	return Source && (Source->IsA<ACataclysmSarcophagusCharacter>() || Source->IsOnlyALook());
}

bool UCataclysmCombatOverlay::IsOverheadBarCandidate(
	const AActor* Actor, const AActor* LocalPlayerPawn)
{
	if (!Actor)
	{
		return false;
	}

	// THE PLAYER'S OWN PAWN IS EXCLUDED BY IDENTITY, not by class, so this stays
	// right if a second pawn class is ever playable and wrong for nobody if one
	// never is. The player's health is on the frame instead, where it can be
	// read without looking away from what is attacking.
	if (Actor == LocalPlayerPawn)
	{
		return false;
	}

	// AND NOTHING HIDDEN, which is how the vision system hides a creature beyond the player's sight: its bar, its
	// rarity name and its status line would otherwise show where it stands. Issues #1820 and #41.
	if (Actor->IsHidden())
	{
		return false;
	}

	// NOR OVER A CREATURE STILL CLIMBING OUT OF THE GROUND, until half of it is out: its name and bar stood over bare floor.
	const ACataclysmEnemyCharacter* const Climber = Cast<ACataclysmEnemyCharacter>(Actor);
	if (Climber && Climber->IsMostlyInTheGround())
	{
		return false;
	}

	return !UCataclysmSkillEffects::IsDead(Actor);
}

float UCataclysmCombatOverlay::AnchorHeightFor(const AActor* Actor)
{
	if (!Actor)
	{
		return AnchorMarginCm;
	}

	// ONE WHOSE BODY IS LOWER THAN ITS CAPSULE SAYS SO ITSELF, for the capsule is among the bounds below: over the Imp's own body,
	// 1.1 m high in a capsule of 1.76 m, the bar would hang in the air.
	const ACataclysmCharacterBase* const Character = Cast<ACataclysmCharacterBase>(Actor);
	if (Character && Character->SeenHeightCm() > 0.0f && Character->GetCapsuleComponent())
	{
		const UCapsuleComponent& Capsule = *Character->GetCapsuleComponent();
		return Character->SeenHeightCm() * Capsule.GetShapeScale() - Capsule.GetScaledCapsuleHalfHeight() + AnchorMarginCm;
	}

	// bOnlyCollidingComponents IS FALSE ON PURPOSE. The placeholder body every
	// character carries is a /Engine/BasicShapes mesh attached to the root, and
	// asking only for colliding components answers with the capsule, which is
	// not always the tallest thing on the actor.
	FVector Origin = FVector::ZeroVector;
	FVector Extent = FVector::ZeroVector;
	Actor->GetActorBounds(/*bOnlyCollidingComponents=*/false, Origin, Extent);

	// MEASURED FROM THE ACTOR'S OWN LOCATION rather than from the bounds
	// centre, because the caller adds this to GetActorLocation. An actor with no
	// components has no bounds at all and gets the margin alone, which is the
	// honest answer for something with no body rather than a guess at one.
	const float TopOfBody = (Origin.Z + Extent.Z) - Actor->GetActorLocation().Z;
	return FMath::Max(TopOfBody, 0.0f) + AnchorMarginCm;
}

bool UCataclysmCombatOverlay::CanReachTheScreen(const FVector& Projected, const FVector2D& ScreenSize, float ReachPx)
{
	// THE Z TEST IS WHAT REJECTS ANYTHING BEHIND THE CAMERA, where X and Y mean nothing. Either value of
	// bClampToZeroPlane works for it: with it true a point behind the camera comes back with Z forced to zero, and with
	// it false the engine's reversed-Z projection makes Z negative there.
	if (Projected.Z <= 0.0)
	{
		return false;
	}

	const double Aside = ScreenSize.X * 0.5;
	return Projected.X >= -Aside && Projected.X <= ScreenSize.X + Aside
		&& Projected.Y >= -ReachPx && Projected.Y <= ScreenSize.Y + ReachPx;
}

float UCataclysmCombatOverlay::RisePixelsFor(float Age)
{
	const float Fraction =
		FMath::Clamp(Age / NumberLifetimeSeconds, 0.0f, 1.0f);
	return NumberRisePixels * Fraction;
}

float UCataclysmCombatOverlay::FadeFor(float Age)
{
	if (Age <= 0.0f)
	{
		return 1.0f;
	}

	if (Age >= NumberLifetimeSeconds)
	{
		return 0.0f;
	}

	// FULLY OPAQUE FIRST, THEN FADING. A number that starts fading immediately
	// is hardest to read at the moment it is most wanted, which is the instant
	// the blow lands.
	const float OpaqueUntil = NumberLifetimeSeconds * NumberOpaqueShare;
	if (Age <= OpaqueUntil)
	{
		return 1.0f;
	}

	const float FadingOver = NumberLifetimeSeconds - OpaqueUntil;
	return FMath::Clamp(1.0f - (Age - OpaqueUntil) / FadingOver, 0.0f, 1.0f);
}

FString UCataclysmCombatOverlay::ArmourRemovedTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	const float Removed = AbilitySystem ? AbilitySystem->ArmourRemovedPercentNow() : 0.0f;
	if (Removed <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(TEXT("Armor -%d%%"), FMath::RoundToInt(Removed));
}

FString UCataclysmCombatOverlay::MarkedTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	return AbilitySystem && AbilitySystem->IsShadowMarked() ? FString(TEXT("Marked")) : FString();
}

FString UCataclysmCombatOverlay::DeathmarkTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	if (!AbilitySystem || !AbilitySystem->IsDeathmarked())
	{
		return FString();
	}
	const int32 Percent = FMath::RoundToInt(AbilitySystem->DeathmarkPercentNow());
	return Percent > 0 ? FString::Printf(TEXT("Deathmarked +%d%%"), Percent) : FString(TEXT("Deathmarked"));
}

FString UCataclysmCombatOverlay::SlowedTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Actor);
	const float Slowed = Creature ? Creature->GroundDownPercentNow() : 0.0f;
	if (Slowed <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(TEXT("Slowed -%d%%"), FMath::RoundToInt(Slowed));
}

FString UCataclysmCombatOverlay::HeldTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Actor);
	return Creature && Creature->IsHeld() ? FString(TEXT("Held")) : FString();
}

FString UCataclysmCombatOverlay::FearedTextFor(const AActor* Actor)
{
	return UCataclysmFear::IsFeared(Actor) ? FString(TEXT("Feared")) : FString();
}

FString UCataclysmCombatOverlay::MaddenedTextFor(const AActor* Actor)
{
	return UCataclysmTeams::IsMaddened(Actor) && !UCataclysmSkillEffects::IsDead(Actor) ? FString(TEXT("Maddened"))
																						  : FString();
}

FString UCataclysmCombatOverlay::SilencedTextFor(const AActor* Actor)
{
	return UCataclysmSilence::IsSilenced(Actor) ? FString(TEXT("Silenced")) : FString();
}

namespace
{
	/**
	 * `Word` while a living actor holds the tag `Named`, else empty. Issue #2379. Each caller keeps its named tag in a
	 * static, because the line over a creature asks for every word in every frame. Issue #3032.
	 */
	FString WordWhileHeld(const AActor* Actor, const FCataclysmNamedTag& Named, const TCHAR* Word)
	{
		const FGameplayTag Tag = Named.Get();
		return Tag.IsValid() && UCataclysmSkillEffects::HasTag(Actor, Tag) && !UCataclysmSkillEffects::IsDead(Actor)
			? FString(Word)
			: FString();
	}
}

FString UCataclysmCombatOverlay::CrippledTextFor(const AActor* Actor)
{
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.Cripple"));
	return WordWhileHeld(Actor, Named, TEXT("Crippled"));
}

FString UCataclysmCombatOverlay::WeakenedTextFor(const AActor* Actor)
{
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.Weaken"));
	return WordWhileHeld(Actor, Named, TEXT("Weakened"));
}

FString UCataclysmCombatOverlay::ShreddedTextFor(const AActor* Actor)
{
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.Shred"));
	return WordWhileHeld(Actor, Named, TEXT("Shredded"));
}

FString UCataclysmCombatOverlay::StunnedTextFor(const AActor* Actor)
{
	static const FCataclysmNamedTag Named(TEXT("State.Stunned"));
	return WordWhileHeld(Actor, Named, TEXT("Stunned"));
}

FString UCataclysmCombatOverlay::WitheringTextFor(const AActor* Actor)
{
	// THE STATUS AND THE COUNT, BOTH. The status lasts exactly as long as the count does, but a count with no
	// status (cleared some other way) or a status with no count shows nothing rather than a misleading figure.
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.Withering"));
	if (WordWhileHeld(Actor, Named, TEXT("Withering")).IsEmpty())
	{
		return FString();
	}
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	const int32 Held = AbilitySystem
		? UCataclysmStacks::Held(AbilitySystem, ECataclysmStackKind::Withering) : 0;
	return Held > 0
		? FString::Printf(TEXT("Withering %d/%d"), Held, UCataclysmStacks::CapFor(ECataclysmStackKind::Withering))
		: FString();
}

FString UCataclysmCombatOverlay::InfernalBrandTextFor(const AActor* Actor)
{
	// THE STATUS, AND THE COUNT WHEN THERE IS ONE. Ruled by the coordinating session on 2026-12-05. UNLIKE WITHERING'S
	// TEXT, THE BARE NAME STAYS WHILE THE STATUS IS HELD WITH NO STACK: an explosion spends the stacks and leaves the
	// status for the rest of its eight seconds, and before this text the effects list named that status, so a spent
	// brand keeps the name it was shown with (`Cataclysm.PlayerEffects.PastEightTheRestAreCountedAsMore`).
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.InfernalBrand"));
	const FString Word = WordWhileHeld(Actor, Named, TEXT("Infernal Brand"));
	if (Word.IsEmpty())
	{
		return FString();
	}
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	const int32 Held = AbilitySystem
		? UCataclysmStacks::Held(AbilitySystem, ECataclysmStackKind::InfernalBrand) : 0;
	return Held > 0
		? FString::Printf(TEXT("Infernal Brand %d/%d"), Held,
						  UCataclysmStacks::CapFor(ECataclysmStackKind::InfernalBrand))
		: Word;
}

FString UCataclysmCombatOverlay::WitheredTextFor(const AActor* Actor)
{
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.Wither"));
	return WordWhileHeld(Actor, Named, TEXT("Withered"));
}

FString UCataclysmCombatOverlay::TouchOfNothingTextFor(const AActor* Actor)
{
	// THE STATUS AND THE COUNT, BOTH, as Withering's text asks.
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.TouchofNothing"));
	if (WordWhileHeld(Actor, Named, TEXT("Touch of Nothing")).IsEmpty())
	{
		return FString();
	}
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	const int32 Held = AbilitySystem
		? UCataclysmStacks::Held(AbilitySystem, ECataclysmStackKind::TouchOfNothing) : 0;
	return Held > 0 ? FString::Printf(TEXT("Touch of Nothing %d"), Held) : FString();
}

FString UCataclysmCombatOverlay::NegatedTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	if (!AbilitySystem || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	const float Since = AbilitySystem->SecondsSinceBuffNegated();
	return Since >= 0.0f && Since <= NegatedShownSeconds ? FString(TEXT("Negated")) : FString();
}

FString UCataclysmCombatOverlay::HeldBuffTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	const FName Held = AbilitySystem ? AbilitySystem->HeldRandomBuff() : FName();
	if (Held.IsNone() || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	// ROUNDED UP, so the last second reads "1s" and a buff still held never reads "0s".
	return FString::Printf(TEXT("%s %ds"), *Held.ToString(),
		FMath::CeilToInt(AbilitySystem->HeldRandomBuffSecondsLeft()));
}

FString UCataclysmCombatOverlay::DamageTypeImmunityTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	if (!AbilitySystem || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	// ONE PART FOR EACH OPEN WINDOW, in the order the component answers them in. ROUNDED UP, as the held buff's
	// seconds are, so the last second reads "1s".
	TArray<FString> Parts;
	for (const FName& DamageType : AbilitySystem->DamageTypesImmuneTo())
	{
		Parts.Add(FString::Printf(TEXT("Immune %s %ds"), *DamageType.ToString(),
			FMath::CeilToInt(AbilitySystem->DamageTypeImmunitySecondsLeft(DamageType))));
	}
	return FString::Join(Parts, TEXT("  "));
}

FString UCataclysmCombatOverlay::KeptStacksTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	if (!AbilitySystem || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	TArray<FString> Parts;
	for (const UCataclysmAbilitySystemComponent::FHeldKeptStacks& Each : AbilitySystem->KeptStacksForDisplay())
	{
		// AND WHETHER THE VOID THESE STACKS ARE HOLDS THE TEN-PIECE'S AURA UP NOW. Ruled 2026-10-17 (O9).
		const bool bVoidAuraUp = Each.Name.Equals(UCataclysmVoidAura::StacksName, ESearchCase::IgnoreCase)
			&& UCataclysmVoidAura::IsUp(AbilitySystem);
		Parts.Add(KeptStacksEntry(Each.Name, Each.Held, Each.Cap, Each.bFreeNextAbility, Each.MorePercent,
								  bVoidAuraUp));
	}
	return FString::Join(Parts, TEXT("  "));
}

FString UCataclysmCombatOverlay::KeptStacksEntry(const FString& Name, int32 Held, int32 Cap, bool bFreeNextAbility,
												 float MorePercent, bool bVoidAuraUp)
{
	FString Entry = FString::Printf(TEXT("%s %d/%d"), Name.IsEmpty() ? TEXT("Stacks") : *Name, Held, Cap);
	// AT THE CAP OF A ROW WHOSE STACKS BUY THE NEXT ABILITY, WHAT THAT PRESS WILL BE. Ruled 2026-10-17.
	if (bFreeNextAbility && Cap > 0 && Held >= Cap)
	{
		Entry += FString::Printf(TEXT(": next ability free, %d%% more damage"), FMath::RoundToInt(MorePercent));
	}
	// AND THE TEN-PIECE'S AURA WHILE IT IS UP. Ruled 2026-10-17 (O9).
	if (bVoidAuraUp)
	{
		Entry += TEXT(", void aura");
	}
	return Entry;
}

FString UCataclysmCombatOverlay::OwedTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	if (!AbilitySystem || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	// ROUNDED UP, so the last point still owed reads "Owed 1".
	const float Owed = AbilitySystem->DelayedDamageOwed();
	return Owed > 0.0f ? FString::Printf(TEXT("Owed %d"), FMath::CeilToInt(Owed)) : FString();
}

FString UCataclysmCombatOverlay::HeldBackTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	if (!AbilitySystem || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	const float Held = AbilitySystem->DamageHeldBack();
	return Held > 0.0f ? FString::Printf(TEXT("Held back %d"), FMath::CeilToInt(Held)) : FString();
}

FString UCataclysmCombatOverlay::BoltedTextFor(const AActor* Actor)
{
	const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(Actor);
	if (!Gadget || Gadget->GadgetsBoltedIn <= 1 || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	return FString::Printf(TEXT("%s x%d"), *FName::NameToDisplayString(Gadget->TypeName, /*bIsBool=*/false),
		Gadget->GadgetsBoltedIn);
}

FString UCataclysmCombatOverlay::TitanfallTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	if (!AbilitySystem || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	TArray<FString> Parts;
	const float Seconds = AbilitySystem->TitanfallUnkillableSecondsLeft();
	if (Seconds > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("cannot die %ds"), FMath::CeilToInt(Seconds)));
	}
	const float Stored = AbilitySystem->TitanfallStoredDamage();
	if (Stored > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("next attack +%d"), FMath::CeilToInt(Stored)));
	}
	return Parts.IsEmpty() ? FString() : FString::Printf(TEXT("Titanfall: %s"), *FString::Join(Parts, TEXT(", ")));
}

FString UCataclysmCombatOverlay::SecondSelfTextFor(const AActor* Actor)
{
	return UCataclysmSecondSelf::IsSecondSelf(Actor) ? FString(TEXT("Second Self")) : FString();
}

FString UCataclysmCombatOverlay::SealBearerTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Actor);
	return Creature && Creature->bIsASealBearer && !UCataclysmSkillEffects::IsDead(Creature)
			&& !OverlayIsAPlayersFollower(Creature)
		? FString(TEXT("Seal Bearer"))
		: FString();
}

FString UCataclysmCombatOverlay::HarbingerTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Actor);
	return Creature && Creature->bPlagueHarbinger && !UCataclysmSkillEffects::IsDead(Creature)
		? FString(TEXT("Harbinger"))
		: FString();
}

FString UCataclysmCombatOverlay::RisenTextFor(const AActor* Actor)
{
	// AND A RISEN OF THE DEATH ARENA, which a headstone raised. Slice 2b of the Death boss.
	// NOT A SKELETON OF CRYPTQUAKE, which has the Risen's body and is one of the floor's creatures.
	return UCataclysmRisenImps::ShowsRisen(Actor)
			|| (Actor && Actor->IsA<ACataclysmGraveRisenCharacter>() && !Actor->IsA<ACataclysmCryptSkeletonCharacter>())
		? FString(TEXT("Risen")) : FString();
}

FString UCataclysmCombatOverlay::DamageCutTextFor(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* AbilitySystem =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	const float Cut = AbilitySystem ? AbilitySystem->DamageCutPercentNow() : 0.0f;
	if (Cut <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(TEXT("Damage -%d%%"), FMath::RoundToInt(Cut));
}

FString UCataclysmCombatOverlay::ChorusTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmChorusSourceCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Chorus"))
		: FString();
}

FString UCataclysmCombatOverlay::BloomTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmBloomCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Bloom"))
		: FString();
}

FString UCataclysmCombatOverlay::GuideTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Actor);
	return Creature && Creature->bGuidesThePlayerForTheFloorRule && !UCataclysmSkillEffects::IsDead(Creature)
		? FString(TEXT("Guide"))
		: FString();
}

FString UCataclysmCombatOverlay::SpireTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmSpireCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Spire"))
		: FString();
}

FString UCataclysmCombatOverlay::BeaconTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmBeaconCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Beacon"))
		: FString();
}

FString UCataclysmCombatOverlay::VeinTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmVeinCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Vein"))
		: FString();
}

FString UCataclysmCombatOverlay::VoidlingTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmVoidlingCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Voidling"))
		: FString();
}

FString UCataclysmCombatOverlay::ProcessionTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Actor);
	if (!Creature || UCataclysmSkillEffects::IsDead(Creature))
	{
		return FString();
	}
	if (Creature->bIsAPoleBearer)
	{
		return TEXT("Pole-Bearer");
	}
	return Creature->IsA<ACataclysmProcessionCoffinCharacter>() && !Creature->bCannotBeHurt ? FString(TEXT("Coffin"))
																							 : FString();
}

FString UCataclysmCombatOverlay::SupplyWagonTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmSupplyWagonCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Supply Wagon"))
		: FString();
}

FString UCataclysmCombatOverlay::HeadstoneTextFor(const AActor* Actor)
{
	const ACataclysmHeadstoneCharacter* Stone = Cast<ACataclysmHeadstoneCharacter>(Actor);
	return Stone && Stone->IsActive() && !UCataclysmSkillEffects::IsDead(Stone) ? FString(TEXT("Headstone")) : FString();
}

FString UCataclysmCombatOverlay::SarcophagusTextFor(const AActor* Actor)
{
	if (!Actor || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	if (Actor->IsA<ACataclysmSarcophagusCharacter>())
	{
		return TEXT("Sarcophagus");
	}
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	return Enemy && Enemy->bIsAVampireLord ? FString(TEXT("Vampire Lord")) : FString();
}

FString UCataclysmCombatOverlay::DemonPrinceTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	return Enemy && Enemy->bIsADemonPrince && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Demon Prince"))
		: FString();
}

FString UCataclysmCombatOverlay::PortalTextFor(const AActor* Actor)
{
	if (!Actor || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	if (Actor->IsA<ACataclysmPortalCharacter>())
	{
		return TEXT("Portal");
	}
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	return Enemy && Enemy->bIsAnAbomination ? FString(TEXT("Abomination")) : FString();
}

FString UCataclysmCombatOverlay::CursedAbominationTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	return Enemy && Enemy->bIsTheCursedAbomination && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Cursed Abomination"))
		: FString();
}

FString UCataclysmCombatOverlay::RiftTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmRiftCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Rift"))
		: FString();
}

FString UCataclysmCombatOverlay::RiftAltarTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmRiftAltarCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Altar"))
		: FString();
}

FString UCataclysmCombatOverlay::SiegeWeaponTextFor(const AActor* Actor)
{
	const ACataclysmSiegeWeaponCharacter* const Weapon = Cast<ACataclysmSiegeWeaponCharacter>(Actor);
	return Weapon && !UCataclysmSkillEffects::IsDead(Weapon) ? FCataclysmSiege::Title(Weapon->Kind()).ToString() : FString();
}

FString UCataclysmCombatOverlay::InfectionBloomTextFor(const AActor* Actor)
{
	return Actor && Actor->IsA<ACataclysmInfectionBloomCharacter>() && !UCataclysmSkillEffects::IsDead(Actor)
		? FString(TEXT("Infection Bloom"))
		: FString();
}

FString UCataclysmCombatOverlay::QuarantineTextFor(const AActor* Actor)
{
	const ACataclysmQuarantineCharacter* Containment = Cast<ACataclysmQuarantineCharacter>(Actor);
	return Containment && !UCataclysmSkillEffects::IsDead(Containment)
		? FString::Printf(TEXT("Quarantine: %s"), *Containment->Holds)
		: FString();
}

FString UCataclysmCombatOverlay::MoraleBreakTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	if (!Enemy || UCataclysmSkillEffects::IsDead(Enemy))
	{
		return FString();
	}
	return Enemy->bIsMoraleLeader ? FString(TEXT("Leader"))
		: Enemy->bIsPanicked ? FString(TEXT("Panicked"))
		: FString();
}

FString UCataclysmCombatOverlay::ContagiousTouchTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	return Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->ContagionStacksApplied > 0
		? FString::Printf(TEXT("Infecting %d"), Enemy->ContagionStacksApplied)
		: FString();
}

FString UCataclysmCombatOverlay::FamishedBeastsTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	return Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->DropsEaten > 0
		? FString::Printf(TEXT("Gorged %d"), Enemy->DropsEaten)
		: FString();
}

FString UCataclysmCombatOverlay::BannerAssailantTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	// NOT ONE THE PLAYER TOOK. Issue #1202, ruled 2026-09-30.
	return Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->bIsABannerAssailant && !OverlayIsAPlayersFollower(Enemy)
		? FString(TEXT("Assailant"))
		: FString();
}

FString UCataclysmCombatOverlay::TitheAngelTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	// NOT ONE THE PLAYER TOOK. Issue #1202, ruled 2026-09-30.
	return Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->bIsATitheAngel && !OverlayIsAPlayersFollower(Enemy)
		? FString(TEXT("Angel"))
		: FString();
}

FString UCataclysmCombatOverlay::ChaosSpawnTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	// NOT ONE THE PLAYER TOOK. Issue #1202, ruled 2026-09-30.
	return Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->bIsAChaosSpawn && !OverlayIsAPlayersFollower(Enemy)
		? FString(TEXT("Chaos Spawn"))
		: FString();
}

FString UCataclysmCombatOverlay::RelicSpiritTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	// NOT ONE THE PLAYER TOOK. Issue #1202, ruled 2026-09-30.
	return Enemy && !UCataclysmSkillEffects::IsDead(Enemy) && Enemy->bIsARelicSpirit && !OverlayIsAPlayersFollower(Enemy)
		? FString(TEXT("Spirit"))
		: FString();
}

FString UCataclysmCombatOverlay::CarcassTextFor(const AActor* Actor)
{
	if (!Actor || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	if (Actor->IsA<ACataclysmCarcassCharacter>())
	{
		return TEXT("Carcass");
	}
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	return Enemy && Enemy->bIsACarrionFeeder ? FString(TEXT("Feeder")) : FString();
}

FString UCataclysmCombatOverlay::DeathModifierTextFor(const AActor* Actor)
{
	if (!Actor || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}

	TArray<FString> Words;
	if (const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor))
	{
		if (Enemy->IsA<ACataclysmBonePyreCharacter>())
		{
			Words.Add(TEXT("Bone Pyre"));
		}
		if (Enemy->bIsASpectralCopy)
		{
			Words.Add(TEXT("Spectral"));
		}
		if (Enemy->bRisenByUndyingWill)
		{
			Words.Add(TEXT("Undying"));
		}
	}
	// AND ON ANY WEARER, since issue #2899: a player wearing a Death modifier Wearer of the Dead lent it is phased out,
	// hidden from creatures' sight, or risen, as a creature is.
	if (UCataclysmEnemyModifiers::IsPhasedOut(Actor))
	{
		Words.Add(TEXT("Phased"));
	}
	if (const ACataclysmCharacterBase* Wearer = Cast<ACataclysmCharacterBase>(Actor))
	{
		if (!Wearer->IsA<ACataclysmEnemyCharacter>() && UCataclysmEnemyModifiers::IsHiddenByShadowStep(Wearer))
		{
			Words.Add(TEXT("Hidden"));
		}
		if (Wearer->bRoseThroughUndyingWill)
		{
			Words.Add(TEXT("Undying"));
		}
	}

	// THE THREE TAGGED ONES BY THEIR STATUS NAMES, and Mortal Reminder and Lingering Decay by what the character's
	// ability system and the zones say, which is what decides them. Those two had no status row until 2026-11-25; their
	// tags are laid now for the player's effects list and do not decide the words here.
	const TCHAR* const StatusNames[] = {TEXT("Final Curse"), TEXT("Soul Tether"), TEXT("Haunting")};
	const TCHAR* const StatusWords[] = {TEXT("Final Curse"), TEXT("Soul Tether"), TEXT("Haunted")};
	for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(StatusNames)); ++Index)
	{
		const FGameplayTag Tag = UCataclysmSkillShapes::StatusTagFor(StatusNames[Index]);
		if (Tag.IsValid() && UCataclysmSkillEffects::HasTag(Actor, Tag))
		{
			Words.Add(StatusWords[Index]);
		}
	}
	if (const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor))
	{
		if (UCataclysmEnemyModifiers::RecoveryCeilingOn(*System) >= 0.0f)
		{
			Words.Add(TEXT("Recovery capped"));
		}
	}
	if (UCataclysmEnemyModifiers::LingeringDecayHealingLessPercentAt(Actor) > 0.0f)
	{
		Words.Add(TEXT("Decaying"));
	}
	return FString::Join(Words, TEXT("  "));
}

FString UCataclysmCombatOverlay::WarModifierTextFor(const AActor* Actor)
{
	if (!Actor || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}

	TArray<FString> WarWords;
	if (const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor))
	{
		// PHALANX'S REDUCTION AS IT STANDS, whole, so the player sees what pulling the pack apart is worth.
		if (UCataclysmEnemyModifiers::Carries(Enemy->ModifierRows, UCataclysmEnemyModifiers::PhalanxRow)
			&& Enemy->PhalanxAlliesCounted > 0)
		{
			WarWords.Add(FString::Printf(TEXT("Phalanx -%d%%"),
										 FMath::RoundToInt(UCataclysmEnemyModifiers::PhalanxDamageReductionFor(
											 Enemy->PhalanxAlliesCounted))));
		}
		if (UCataclysmEnemyModifiers::IsArtilleryBarrageInTheAir(Enemy))
		{
			WarWords.Add(TEXT("Barrage"));
		}
	}

	// 1 ON 1 ON BOTH IT HOLDS, the carrier and the player, while its ring stands. 2026-12-03.
	if (ACataclysmOneOnOneArena::Holding(Actor) != nullptr)
	{
		WarWords.Add(TEXT("1 On 1"));
	}

	// THE ONE BUFF AND THE ONE DEBUFF BY THEIR STATUS NAMES: Drums of War on a creature, Battle Cry on a character of
	// the players' side. Commander is not named here: several things grant it, and this line names what War's
	// modifiers add.
	const TCHAR* const WarStatusNames[] = {TEXT("Drums of War"), TEXT("Battle Cry")};
	for (const TCHAR* StatusName : WarStatusNames)
	{
		const FGameplayTag Tag = UCataclysmSkillShapes::StatusTagFor(StatusName);
		if (Tag.IsValid() && UCataclysmSkillEffects::HasTag(Actor, Tag))
		{
			WarWords.Add(StatusName);
		}
	}
	return FString::Join(WarWords, TEXT("  "));
}

FString UCataclysmCombatOverlay::VoidModifierTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	if (!Enemy || UCataclysmSkillEffects::IsDead(Enemy))
	{
		return FString();
	}
	TArray<FString> VoidWords;
	if (Enemy->VoidModifierState.bIsASplitHalf)
	{
		VoidWords.Add(TEXT("Split"));
	}
	if (Enemy->VoidModifierState.bFieldStands)
	{
		VoidWords.Add(TEXT("Nullification Field"));
	}
	return FString::Join(VoidWords, TEXT("  "));
}

FString UCataclysmCombatOverlay::PlaguebearerTextFor(const AActor* Actor)
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Actor);
	if (!Enemy || UCataclysmSkillEffects::IsDead(Enemy))
	{
		return FString();
	}
	if (Enemy->bIsPlaguebearer)
	{
		return TEXT("Plaguebearer");
	}
	// THE STACKS READ BACK FROM THE CREATURE'S OWN MULTIPLIER, so the word cannot disagree with the damage it deals.
	const float Multiplier = Enemy->DamageMultiplierFrom(ACataclysmEnemyCharacter::PlaguebearerDamageSource);
	const int32 Stacks = FMath::RoundToInt(
		(Multiplier - 1.0f) * 100.0f / UCataclysmDungeonModifierEffects::PlaguebearerDamagePercentPerStack);
	return Stacks > 0 ? FString::Printf(TEXT("Diseased %d"), Stacks) : FString();
}

FString UCataclysmCombatOverlay::StatusLineFor(const AActor* Actor)
{
	TArray<FString> Parts;
	for (const FString& Part :
		 {BoltedTextFor(Actor), SecondSelfTextFor(Actor), HarbingerTextFor(Actor), SealBearerTextFor(Actor), RisenTextFor(Actor), GuideTextFor(Actor),
		  ProcessionTextFor(Actor), SupplyWagonTextFor(Actor),
		  ChorusTextFor(Actor), BloomTextFor(Actor), HeadstoneTextFor(Actor),
		  SpireTextFor(Actor), BeaconTextFor(Actor), VeinTextFor(Actor), VoidlingTextFor(Actor),
		  SarcophagusTextFor(Actor), DemonPrinceTextFor(Actor), PortalTextFor(Actor), CursedAbominationTextFor(Actor), CarcassTextFor(Actor),
		  RiftTextFor(Actor), RiftAltarTextFor(Actor), SiegeWeaponTextFor(Actor),
		  InfectionBloomTextFor(Actor), PlaguebearerTextFor(Actor), MoraleBreakTextFor(Actor),
		  ContagiousTouchTextFor(Actor), FamishedBeastsTextFor(Actor), RelicSpiritTextFor(Actor),
		  ChaosSpawnTextFor(Actor), BannerAssailantTextFor(Actor), TitheAngelTextFor(Actor),
		  QuarantineTextFor(Actor),
		  // AND WHAT DEATH'S MODIFIERS HAVE DONE. 2026-11-24.
		  DeathModifierTextFor(Actor),
		  // AND WHAT WAR'S DO, beside them. 2026-11-25.
		  WarModifierTextFor(Actor),
		  // AND WHAT THE VOID'S DO, beside them. 2026-12-22.
		  VoidModifierTextFor(Actor),
		  ArmourRemovedTextFor(Actor), MarkedTextFor(Actor), SlowedTextFor(Actor), HeldTextFor(Actor), FearedTextFor(Actor),
		  MaddenedTextFor(Actor),
		  // THE FOUR TAGGED DEBUFFS, by name only, beside Madness. Issue #2379.
		  CrippledTextFor(Actor), WeakenedTextFor(Actor), ShreddedTextFor(Actor), StunnedTextFor(Actor),
		  // AND FAMINE'S WITHERING COUNT AND ITS SLOW. Issue #1722. Empty for every creature: only a player is hit
		  // by Withering Blows.
		  WitheringTextFor(Actor), WitheredTextFor(Actor),
		  // AND A CREATURE'S INFERNAL BRAND COUNT, beside them. 2026-12-05. Empty for every creature, for the same reason.
		  InfernalBrandTextFor(Actor),
		  // AND VOID'S TOUCH OF NOTHING AND ITS REFUSALS. Issue #1722. Empty for every creature, for the same reason.
		  TouchOfNothingTextFor(Actor), NegatedTextFor(Actor),
		  SilencedTextFor(Actor),
		  DamageCutTextFor(Actor),
		  DeathmarkTextFor(Actor),
		  // THE BUFF A WORN ROW DREW, LAST. Ruled 2026-10-12. Empty for every creature today: none wears a row.
		  HeldBuffTextFor(Actor),
		  // AND THE DAMAGE TYPES IT IS IMMUNE TO FOR A TIME, after the buff's. Ruled 2026-10-12. Empty for every
		  // creature today, for the same reason.
		  DamageTypeImmunityTextFor(Actor),
		  KeptStacksTextFor(Actor),
		  // AND THE DELAYED DAMAGE IT STILL OWES, last. Ruled 2026-10-12. Empty for every creature today, for the
		  // same reason.
		  OwedTextFor(Actor)})
	{
		if (!Part.IsEmpty())
		{
			Parts.Add(Part);
		}
	}
	return FString::Join(Parts, TEXT("  "));
}

FString UCataclysmCombatOverlay::WordsAboveTheBar(const FString& RarityName, int32 MadnessStacks)
{
	if (MadnessStacks <= 0)
	{
		return RarityName;
	}
	const FString Stacks = FString::Printf(TEXT("Madness %d"), MadnessStacks);
	return RarityName.IsEmpty() ? Stacks : RarityName + TEXT("  ") + Stacks;
}

FString UCataclysmCombatOverlay::ImmuneToPlayerTextFor(const AActor* Actor, const AActor* LocalPlayerPawn)
{
	if (!Actor || !LocalPlayerPawn || Actor == LocalPlayerPawn || UCataclysmSkillEffects::IsDead(Actor))
	{
		return FString();
	}
	const UCataclysmAbilitySystemComponent* Its =
		Cast<UCataclysmAbilitySystemComponent>(
			UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	const UAbilitySystemComponent* ThePlayers =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(LocalPlayerPawn);
	// THE FUNCTION THAT REFUSES THE BLOW ANSWERS, so the word is shown exactly while the player's damage is refused.
	return Its && ThePlayers && Its->IsImmuneToDamageOf(ThePlayers) ? FString(TEXT("Immune to you")) : FString();
}

FString UCataclysmCombatOverlay::StatusLineFor(const AActor* Actor, const AActor* LocalPlayerPawn)
{
	// AFTER EVERYTHING ELSE ON THE LINE: what the creature is comes first, and this is being done to the player's
	// blows on it. Ruled 2026-10-12.
	const FString Line = StatusLineFor(Actor);
	const FString Immune = ImmuneToPlayerTextFor(Actor, LocalPlayerPawn);
	if (Immune.IsEmpty())
	{
		return Line;
	}
	return Line.IsEmpty() ? Immune : Line + TEXT("  ") + Immune;
}

bool UCataclysmCombatOverlay::VitalsOf(const AActor* Actor, float& OutHealth,
									   float& OutMaxHealth)
{
	const UCataclysmVitalAttributeSet* Vitals = VitalsSetOf(Actor);
	if (!Vitals)
	{
		return false;
	}

	OutHealth = Vitals->GetHealth();
	OutMaxHealth = Vitals->GetMaxHealth();
	return true;
}

float UCataclysmCombatOverlay::HealthReservedOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Reserving =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	return Reserving ? Reserving->HealthReserved() : 0.0f;
}

float UCataclysmCombatOverlay::HealthCountedOf(const AActor* Actor)
{
	return VitalsSetOf(Actor) ? UCataclysmHealthDebt::HealthCounted(UCataclysmTargeting::AbilitySystemOf(Actor)) : -1.0f;
}

float UCataclysmCombatOverlay::FervourCountedOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Holding =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	return Holding && Holding->GetSet<UCataclysmClassResourceAttributeSet>() ? Holding->FervourCountedAsHeld() : -1.0f;
}

float UCataclysmCombatOverlay::ManaReservedOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Reserving =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	return Reserving ? Reserving->ManaReserved() : 0.0f;
}

float UCataclysmCombatOverlay::TemporaryAbsorbOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Absorbing =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	return Absorbing ? FMath::Max(0.0f, Absorbing->TemporaryAbsorbHeld()) : 0.0f;
}

float UCataclysmCombatOverlay::AbsorbSegmentFractionFor(float Absorb, float MaxShield)
{
	if (Absorb <= 0.0f)
	{
		return 0.0f;
	}
	return Absorb / (FMath::Max(0.0f, MaxShield) + Absorb);
}

FString UCataclysmCombatOverlay::ShieldBarTextFor(float Shield, float MaxShield, float Absorb, float LeechPart,
												  bool bBarrier)
{
	if (Absorb <= 0.0f)
	{
		return PoolTextFor(Shield, MaxShield);
	}

	// THE LEECH PART NAMED APART, issue #3035, and never more than the whole. NEVER ROUNDED AWAY, the rule `FigureFor`
	// follows for a damage number.
	const float Leech = FMath::Clamp(LeechPart, 0.0f, Absorb);
	const float Rest = Absorb - Leech;
	TArray<FString> Parts;
	if (Leech >= AbsorbPartFloor)
	{
		// "BARRIER" ONCE CRITICAL STRIKES OR HEALING WITHOUT ROOM FILL IT TOO (Thick Skin and Glutton, 2026-12-21), the
		// word their sentences use.
		Parts.Add(FString::Printf(TEXT("%d %s"), FigureFor(Leech), bBarrier ? TEXT("barrier") : TEXT("overleech")));
	}
	if (Rest >= AbsorbPartFloor || Parts.IsEmpty())
	{
		Parts.Add(FString::Printf(TEXT("%d absorb"), FigureFor(Parts.IsEmpty() ? Absorb : Rest)));
	}

	// EACH PART AFTER THE POOL'S FIGURES TAKES A "+"; WITH NO ENERGY SHIELD THE FIRST STANDS ALONE, as before.
	FString Text = MaxShield > 0.0f ? PoolTextFor(Shield, MaxShield) : FString();
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		const bool bFirstAlone = Text.IsEmpty() && Index == 0;
		Text += bFirstAlone ? Parts[Index] : FString::Printf(TEXT("  +%s"), *Parts[Index]);
	}
	return Text;
}

float UCataclysmCombatOverlay::LeechAbsorbOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Absorbing =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	return Absorbing ? FMath::Clamp(Absorbing->LeechAbsorbHeld(), 0.0f, FMath::Max(0.0f, Absorbing->TemporaryAbsorbHeld()))
					 : 0.0f;
}

namespace CataclysmAbsorbPopup
{
	/** A percentage as the pop-up writes it: whole when it is whole, else to one decimal. */
	FString PercentText(float Percent)
	{
		return FMath::IsNearlyEqual(Percent, FMath::RoundToFloat(Percent), 0.001f)
			? FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Percent))
			: FString::Printf(TEXT("%.1f%%"), Percent);
	}
}

TArray<FString> UCataclysmCombatOverlay::AbsorbPopupLinesFor(float Absorb, float LeechPart, float LeechCapPercent,
															  float MaxHealth, float LeechDecayPercentPerSecond,
															  const FString& LeechSource,
															  float CriticalStrikeKeepsItSeconds,
															  float HealingKeepsItSeconds)
{
	TArray<FString> Lines;
	if (Absorb <= 0.0f)
	{
		return Lines;
	}
	const float Leech = FMath::Clamp(LeechPart, 0.0f, Absorb);
	const float Rest = Absorb - Leech;

	if (Leech >= AbsorbPartFloor)
	{
		// ITS CAP, WHEN ONE IS KNOWN: the largest row's per cent of the whole maximum health, as `NoteLeechHealed` caps it.
		const float Cap = MaxHealth * LeechCapPercent / 100.0f;
		// ONE BARRIER WITH THREE SOURCES (Thick Skin, Glutton and Open Wounds, 2026-12-21): each that can fill it is named,
		// and what a player without Open Wounds holds never says "overleech". A decay row is held with every cap row, so
		// its figure says whether leech can fill it.
		const bool bCriticalStrikesFillIt = CriticalStrikeKeepsItSeconds > 0.0f;
		const bool bHealingFillsIt = HealingKeepsItSeconds > 0.0f;
		const bool bBarrier = bCriticalStrikesFillIt || bHealingFillsIt;
		const bool bLeechFillsIt = !bBarrier || LeechDecayPercentPerSecond > 0.0f;
		TArray<FString> Sources;
		if (bCriticalStrikesFillIt)
		{
			Sources.Add(TEXT("your critical strikes"));
		}
		if (bHealingFillsIt)
		{
			Sources.Add(TEXT("healing you have no room for"));
		}
		if (bLeechFillsIt)
		{
			Sources.Add(LeechSource.IsEmpty() ? FString(TEXT("your passive tree")) : LeechSource);
		}
		const FString LastSource = Sources.Pop();
		const FString Source = Sources.IsEmpty()
			? LastSource
			: FString::Printf(TEXT("%s and %s"), *FString::Join(Sources, TEXT(", ")), *LastSource);
		const TCHAR* Named = bBarrier ? TEXT("Barrier") : TEXT("Overleech");
		Lines.Add(LeechCapPercent > 0.0f && MaxHealth > 0.0f
			? FString::Printf(TEXT("%s from %s: %d of at most %d (%s of maximum health)"), Named, *Source,
							  FigureFor(Leech), FigureFor(Cap), *CataclysmAbsorbPopup::PercentText(LeechCapPercent))
			: FString::Printf(TEXT("%s from %s: %d"), Named, *Source, FigureFor(Leech)));
		// WITH ONE OF THE TWO ALONE, all of it goes when its seconds end. ELSE each keeps all of it for its own seconds, and
		// a line below says what happens after them.
		const bool bOneAlone = bCriticalStrikesFillIt != bHealingFillsIt && !bLeechFillsIt;
		if (bCriticalStrikesFillIt)
		{
			const FString Kept = FString::SanitizeFloat(CriticalStrikeKeepsItSeconds, 0);
			Lines.Add(bOneAlone
				? FString::Printf(TEXT("All of it is lost %s seconds after your last critical strike"), *Kept)
				: FString::Printf(TEXT("None of it is lost for %s seconds after a critical strike"), *Kept));
		}
		if (bHealingFillsIt)
		{
			const FString Kept = FString::SanitizeFloat(HealingKeepsItSeconds, 0);
			Lines.Add(bOneAlone
				? FString::Printf(TEXT("All of it is lost %s seconds after the last such healing"), *Kept)
				: FString::Printf(TEXT("None of it is lost for %s seconds after such healing"), *Kept));
		}
		if (bCriticalStrikesFillIt && bHealingFillsIt && !bLeechFillsIt)
		{
			Lines.Add(TEXT("Then all of it is lost at once"));
		}
		if (LeechDecayPercentPerSecond > 0.0f)
		{
			// "NOT LEECHING" IS NO LEECH PAYMENT IN THE LAST SECOND, as `DecayLeechAbsorb` reads it.
			Lines.Add(FString::Printf(TEXT("It loses %s of maximum health a second once you have not leeched for a second"),
									  *CataclysmAbsorbPopup::PercentText(LeechDecayPercentPerSecond)));
		}
	}
	if (Rest >= AbsorbPartFloor || Lines.IsEmpty())
	{
		Lines.Add(FString::Printf(TEXT("Absorb from your enchantments (overheal or a timed shield): %d"),
								  FigureFor(Lines.IsEmpty() ? Absorb : Rest)));
	}

	// THE ORDER THE DAMAGE PATH USES: `UCataclysmDamageCalculation::Resolve`, step 6b, takes the absorb before the
	// mana of step 7, the energy shield of step 8 and health.
	Lines.Add(TEXT("Damage takes it first, before energy shield and health"));
	return Lines;
}

FString UCataclysmCombatOverlay::LeechAbsorbSourceOf(const AActor* Actor)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	const ACataclysmPlayerState* State = Pawn ? Pawn->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	const UCataclysmAbilitySystemComponent* Absorbing =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	if (!State || !Absorbing)
	{
		return FString();
	}
	float Value = 0.0f;
	const FString Source = UCataclysmPassiveTree::LargestRowSourceFor(
		State->GetPassiveAllocation(), UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(),
		State->CarriedDamageTypes(), FString(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat), Value);
	// ONLY A ROW THAT GRANTS THE CAP HELD. `RefreshAttributes` counts a reduced allocation when gear that paid for
	// points is off, so the allocation's largest row can be one the ability system does not hold.
	const float Held = Absorbing->LargestOfItsRows(FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat));
	return !Source.IsEmpty() && FMath::IsNearlyEqual(Value, Held, 0.01f) ? Source : FString();
}

TArray<FString> UCataclysmCombatOverlay::AbsorbPopupLinesOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Absorbing =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	if (!Absorbing)
	{
		return TArray<FString>();
	}
	float Health = 0.0f;
	float MaxHealth = 0.0f;
	VitalsOf(Actor, Health, MaxHealth);
	return AbsorbPopupLinesFor(
		TemporaryAbsorbOf(Actor), LeechAbsorbOf(Actor), Absorbing->BarrierCapPercent(), MaxHealth,
		Absorbing->LargestOfItsRows(FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbDecayStat)),
		LeechAbsorbOf(Actor) >= AbsorbPartFloor ? LeechAbsorbSourceOf(Actor) : FString(),
		Absorbing->CriticalStrikeBarrierSeconds(), Absorbing->HealingBarrierSeconds());
}

bool UCataclysmCombatOverlay::CriticalStrikesFillTheBarrierOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Absorbing =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	return Absorbing && Absorbing->CriticalStrikeBarrierSeconds() > 0.0f;
}

bool UCataclysmCombatOverlay::HealingFillsTheBarrierOf(const AActor* Actor)
{
	const UCataclysmAbilitySystemComponent* Absorbing =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	return Absorbing && Absorbing->HealingBarrierSeconds() > 0.0f;
}

bool UCataclysmCombatOverlay::IsOverBar(const FVector2D& Point, float Left, float Top, float Width, float Height)
{
	return Point.X >= Left && Point.X <= Left + Width && Point.Y >= Top && Point.Y <= Top + Height;
}

bool UCataclysmCombatOverlay::ShieldOf(const AActor* Actor, float& OutShield,
									   float& OutMaxShield)
{
	const UCataclysmVitalAttributeSet* Vitals = VitalsSetOf(Actor);
	if (!Vitals)
	{
		return false;
	}

	OutShield = Vitals->GetEnergyShield();

	// THE MAXIMUM IS ASKED FOR RATHER THAN READ, since issue #1973. A row that
	// SCALES max_energy_shield -- Hollow Crown grants 4% more for each minion
	// held -- is never folded into the attribute, so a bar drawn from the
	// attribute would be shorter than the shield the character can actually
	// hold. The same one function answers the clamp in
	// UCataclysmVitalAttributeSet, so the bar and the clamp cannot disagree.
	OutMaxShield = Vitals->MaximumEnergyShieldAsked();
	return true;
}

bool UCataclysmCombatOverlay::ManaOf(const AActor* Actor, float& OutMana,
									 float& OutMaxMana)
{
	const UCataclysmVitalAttributeSet* Vitals = VitalsSetOf(Actor);
	if (!Vitals)
	{
		return false;
	}

	OutMana = Vitals->GetMana();
	OutMaxMana = Vitals->GetMaxMana();
	return true;
}

float UCataclysmCombatOverlay::ReservedFervourOf(const AActor* Actor)
{
	return FMath::Max(0.0f, UCataclysmCommand::ReservedFervourOf(Actor));
}

FString UCataclysmCombatOverlay::ReservedTextFor(float Reserved)
{
	return Reserved > 0.0f
		? FString::Printf(TEXT("%d reserved"), FMath::CeilToInt(Reserved))
		: FString();
}

bool UCataclysmCombatOverlay::FervourOf(const AActor* Actor, float& OutFervour,
										float& OutMaxFervour)
{
	// THROUGH THE INTERFACE, the same way `VitalsSetOf` above reaches the vital
	// set, so this works for a player whose ability system lives on its player
	// state without knowing that it does.
	const UAbilitySystemComponent* AbilitySystem =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
	const UCataclysmClassResourceAttributeSet* Resource =
		AbilitySystem
			? AbilitySystem->GetSet<UCataclysmClassResourceAttributeSet>()
			: nullptr;
	if (!Resource)
	{
		return false;
	}

	// A GENERATOR AND NOT MERELY A POOL. Every class has a maximum of 100, so
	// asking about the maximum would answer true for every character in the game
	// and draw a bar that could only ever read zero. Asking whether anything can
	// move it makes the bar's appearance mean "the generator node you spent on
	// is working", which is what the project owner needs to see. Issue #954.
	//
	// OR ANYTHING RESERVED, since issue #2787. A character with no generator can
	// hold a skill gadget, a skill trap or a set bonus's minion, each of which
	// reserves, and the player must be able to see that part of the pool held.
	//
	// OR A WAR FERVOUR RATE, since 2026-11-25: the War classes' rates have no attribute, so `HasAGenerator` cannot see
	// them, and a Bulwark, Berserker or Saboteur holding its starting node drew no bar. `FCataclysmWarFervour::HasARate`.
	if (!UCataclysmFervour::HasAGenerator(AbilitySystem) && !FCataclysmWarFervour::HasARate(AbilitySystem)
		&& ReservedFervourOf(Actor) <= 0.0f)
	{
		return false;
	}

	OutFervour = Resource->GetClassResource();
	OutMaxFervour = Resource->MaximumClassResourceAsked();
	return true;
}

void UCataclysmCombatOverlay::Record(const AActor* Struck,
									 const FCataclysmIncomingHit& Hit,
									 const FCataclysmDamageResult& Outcome)
{
	if (!Struck || !DamageNumbersEnabled())
	{
		return;
	}

	const UWorld* World = Struck->GetWorld();
	if (!World)
	{
		return;
	}

	// ASKED OF THE STRUCK ACTOR'S OWN WORLD, so a hit landing in a world with no
	// local player -- a dedicated server, and every automation test -- takes the
	// null path and draws nothing rather than reaching for whatever world
	// happens to be current.
	//
	// THIS RUNS ON THE AUTHORITY, WHICH IS WHY A REMOTE CLIENT WOULD SEE NO
	// NUMBERS. A gameplay effect only executes on the authority, so in a session
	// with a remote player every number is made in the server's process. Nothing
	// is broken today, because the sandbox runs standalone and authority and the
	// local player are the same process. Issue #651 records what a gameplay cue
	// would take. The BARS are not affected: they read replicated Health and
	// MaxHealth every frame rather than reacting to an event.
	const APlayerController* Controller = World->GetFirstPlayerController();
	ACataclysmHUD* HeadsUpDisplay =
		Controller ? Cast<ACataclysmHUD>(Controller->GetHUD()) : nullptr;
	if (!HeadsUpDisplay)
	{
		return;
	}

	float HealthRemaining = 0.0f;
	float MaxHealth = 0.0f;
	VitalsOf(Struck, HealthRemaining, MaxHealth);

	if (!ShouldShowNumberFor(Hit, Outcome, HealthRemaining))
	{
		return;
	}

	FCataclysmDamageNumber Number;
	Number.Text = TextFor(Outcome);
	Number.Colour = ColourFor(Outcome);
	Number.Scale = ScaleFor(Hit, Outcome);
	Number.StartedAt = World->GetTimeSeconds();
	Number.WorldAnchor = FCataclysmBodySlide::SeenAt(*Struck)
		+ FVector(0.0f, 0.0f, AnchorHeightFor(Struck));

	HeadsUpDisplay->AddDamageNumber(Number);
}

const TCHAR* UCataclysmCombatOverlay::ProjectileConsumedWord = TEXT("Consumed");

void UCataclysmCombatOverlay::RecordProjectileConsumed(const AActor* Shot, const FVector& Where)
{
	// THE PATH `Record` TAKES, with a word and no hit: the shot's own world, its first player controller, its heads-up
	// display. Ruled 2026-10-17 (O9). A world with no local player draws nothing.
	const UWorld* World = Shot ? Shot->GetWorld() : nullptr;
	if (!World || !DamageNumbersEnabled())
	{
		return;
	}
	const APlayerController* Controller = World->GetFirstPlayerController();
	ACataclysmHUD* HeadsUpDisplay = Controller ? Cast<ACataclysmHUD>(Controller->GetHUD()) : nullptr;
	if (!HeadsUpDisplay)
	{
		return;
	}
	FCataclysmDamageNumber Number;
	Number.Text = ProjectileConsumedWord;
	Number.Colour = ColourFromHex(NothingThroughHex);
	Number.StartedAt = World->GetTimeSeconds();
	Number.WorldAnchor = Where;
	HeadsUpDisplay->AddDamageNumber(Number);
}
