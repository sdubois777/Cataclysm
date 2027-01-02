// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmEmptyHand.h"
#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmChorus.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmMeshWidth.h"
#include "AbilitySystem/CataclysmProjectileEffect.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
// For what a blow resolved to, so a burn is refused on an evaded one.
// Issue #1156.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
// For the ailment a firing row states, laid on what the shot lands on. Issue #2580.
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDeployableSelfBlast.h"
// For the firing skill's row, captured when the shot is fired. Issue #2764, slice 2a.
#include "Character/CataclysmPlayerFigure.h"
#include "Character/CataclysmSkillLevels.h"
// For a character that sends a shot back rather than being struck by it: the War Cataclysm's boss, 2026-12-11.
#include "Character/CataclysmCharacterBase.h"
// For War's Shield Wall, which a projectile's damage asks of what it lands on. 2026-11-25.
#include "Character/CataclysmEnemyModifiers.h"
// For the Fervour each enemy a shot lands on earns. Issue #1515.
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmOrbit.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTerrain.h"
// For the Null Emperor ten-piece's aura, which consumes an enemy's shot in flight, and the word it shows.
#include "AbilitySystem/CataclysmVoidAura.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Cataclysm.h"
// For the skill that fired it, which its blows carry. Issue #41, slice 4.
#include "Abilities/GameplayAbility.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

const TCHAR* ACataclysmProjectile::EndBurstMetresStat = TEXT("projectile_end_burst_metres");
const TCHAR* ACataclysmProjectile::EndBurstDamageStat = TEXT("projectile_end_burst_damage");

namespace
{
	/**
	 * A projectile with less than this left to travel has arrived.
	 *
	 * Compared against the remaining range rather than against zero so that
	 * floating point cannot leave one with a hundredth of a centimetre to go and
	 * another step to take.
	 */
	constexpr float CataclysmProjectileArrivedWithinCm = 0.1f;

	/**
	 * A cap on how much of one frame a single step may cover.
	 *
	 * A step is swept, so a long one is not a correctness problem in itself: the
	 * capsule still covers every place the projectile passed. It is a problem
	 * for the ORDER of what it passed. A projectile that does not pierce should
	 * stop at the first enemy and then not exist for the second, and a step long
	 * enough to contain both makes that ordering a property of the sweep rather
	 * than of time. A tenth of a second at the fastest designed speed -- Chain
	 * of Coals at 2000 centimetres per second -- is two metres.
	 */
	constexpr float CataclysmProjectileLongestStepSeconds = 0.1f;

	/**
	 * The most of a turn a circling shot moves in one sub-step: a forty-eighth, seven and a half degrees. A circle is
	 * flown as straight pieces, each swept for the enemies on it, and a piece is a chord that cuts inside the circle; at
	 * this size the chord comes no nearer the centre than 99.8% of the radius. `CataclysmProjectileLongestStepSeconds`,
	 * a tenth of a second, would be 72 degrees of Skirmish's half-second turn. Skirmish's skill enchantment, WAR-SW-S-2.
	 */
	constexpr float CataclysmProjectileCircleStepsPerTurn = 48.0f;

	/**
	 * How long a finished projectile hangs about before being destroyed.
	 *
	 * NOT DESTROYED OUTRIGHT, so that whatever is listening on OnFinished can
	 * still read where it stopped. Short enough that a real game never has one
	 * of these on screen for a frame that matters.
	 */
	constexpr float CataclysmProjectileLingerSeconds = 0.01f;
}

/**
 * Why a flight ended, in the words the line `ACataclysmProjectile::Finish` logs and `WhyItStopped` answers. NAMED, NOT
 * ANONYMOUS, because a unity build joins this file with others. The end of its range is also the header's starting
 * value of `StopReason`, written there as the same words.
 */
namespace CataclysmProjectileStopReasons
{
	static const TCHAR* const StruckAnEnemy = TEXT("it struck an enemy");
	static const TCHAR* const OutOfPierces = TEXT("it ran out of pierces");
	static const TCHAR* const Blocked = TEXT("something solid blocked it");
	static const TCHAR* const EndOfRange = TEXT("it reached the end of its range");
	static const TCHAR* const CameBack = TEXT("it came back to where it started");
	static const TCHAR* const NothingLeftToGlanceTo = TEXT("it had nothing left to glance to");
	static const TCHAR* const ConsumedByAVoidAura = TEXT("a void aura consumed it");
	static const TCHAR* const SentBack = TEXT("the one it reached sent it back");
	static const TCHAR* const CircledItsTime = TEXT("it circled its thrower for its seconds");
	static const TCHAR* const ThrowerGone = TEXT("the thrower it circled is gone");
	static const TCHAR* const CaughtByCoils = TEXT("a coil caught it");
	static const TCHAR* const RecalledToTheHand = TEXT("its thrower took it back into the hand");

}

ACataclysmProjectile::ACataclysmProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// NOT DECORATION, and this project has been caught by its absence twice. An
	// actor whose components are all non-scene components has no root component,
	// and an actor with no root component reports its location as the world
	// origin however it was spawned.
	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);

	// A COMPONENT FOR A PROJECTILE THAT IS A PHYSICAL OBJECT, and nothing in it
	// by default. Scaled in Fire, once BodyRadiusCm is known -- a piercing
	// skill's projectile is as wide as the line it hits along, and everything
	// else uses the standard body width.
	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(
		TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(Anchor);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// IT USED TO LOAD `/Engine/BasicShapes/Sphere` HERE AND THAT WAS THE SINGLE
	// WORST-LOOKING THING IN THE GAME. The engine sphere has no material
	// assigned, so it renders with Unreal's default grey. Every player fire bolt
	// was a grey ball with a particle effect stuck around it, which is what the
	// project owner meant on 2026-08-22 by "still just shooting regular looking
	// grey orbs with some mediocre effects on them". Issue #811.
	//
	// THE REASON IT WAS ADDED HAS GONE. The comment that stood here said
	// "SOMETHING TO SEE. Until this, every projectile in the game was
	// invisible", and that was true: the actor's only component was the anchor
	// and no effect existed. `NS_Proj_Body` was built in #558 and
	// `UCataclysmProjectileEffect::AttachTo` gives every projectile a head, a
	// trail and a light. The particle system IS the body of a magic bolt, and a
	// grey ball inside it is not a fallback, it is something drawn on top of the
	// art.
	//
	// A PROJECTILE THAT IS A REAL OBJECT STILL DRAWS A MESH, which is why the
	// component stays. `SetBodyMesh` is how the Brute's thrown rock arrives, and
	// a rock is a thing rather than a spell.
	//
	// WHAT THIS COSTS. A projectile whose effect is refused draws nothing at
	// all. `FXT_Enemy` refuses one past 4000 cm, outside the view frustum, or
	// beyond twenty live instances -- so what is lost is a grey ball in
	// situations where the effect was already judged not worth drawing.
}

void ACataclysmProjectile::SetBodyMesh(UStaticMesh* Mesh)
{
	if (!PlaceholderBody)
	{
		return;
	}

	if (Mesh)
	{
		PlaceholderBody->SetStaticMesh(Mesh);
	}

	const UStaticMesh* Shown = PlaceholderBody->GetStaticMesh();
	if (!Shown)
	{
		// NO MESH IS THE NORMAL CASE AND NOT A FAILURE. Since 2026-08-22 the
		// constructor loads nothing, so every projectile that was not handed a
		// real object arrives here with an empty component and is drawn entirely
		// by NS_Proj_Body. There is nothing to size. It also covers the Brute
		// throwing without the Paragon pack installed: no rock, no mesh, and the
		// throw still flies and still deals damage.
		return;
	}

	// FROM THE MESH'S OWN BOUNDS, so that a rock out of an art pack and an
	// engine primitive both come out at BodyRadiusCm. The arithmetic is shared
	// with the debris burst and with the rock the Brute carries, because the
	// three of them drawing the same asset at different sizes is issue #453.
	const float Scale = CataclysmMeshWidth::ScaleFor(Shown, BodyRadiusCm);
	if (Scale <= 0.0f)
	{
		// Nothing to scale: no width, or no radius asked for. Left alone rather
		// than collapsed to nothing.
		return;
	}

	PlaceholderBody->SetRelativeScale3D(FVector(Scale, Scale, Scale));
}

void ACataclysmProjectile::SetBodyMaterial(UMaterialInterface* Material)
{
	for (int32 Slot = 0; Material && PlaceholderBody && Slot < PlaceholderBody->GetNumMaterials(); ++Slot)
	{
		PlaceholderBody->SetMaterial(Slot, Material);
	}
}

bool ACataclysmProjectile::bNextShotDrawsNoGlow = false;

ACataclysmProjectile* ACataclysmProjectile::FallOnto(AActor* Source, const FVector& Where, const FVector& FromSide,
												   float Seconds, float BodyRadiusCm, UStaticMesh* Body,
												   const FGameplayTagContainer& ColourTags, bool bPointsAlong,
												   bool bGlows)
{
	if (!Source || Seconds <= 0.0f || BodyRadiusCm <= 0.0f)
	{
		return nullptr;
	}
	FVector Side = FromSide.GetSafeNormal2D();
	if (Side.IsNearlyZero())
	{
		Side = FVector::ForwardVector;
	}
	const FVector From = Where + Side * FallsFromSideCm + FVector(0.0f, 0.0f, FallsFromHeightCm);

	// A LOB WITH A FLIGHT TIME, PIERCING EVERYTHING AND DEALING NOUGHT, as Infernal Rain's ball is fired; then made only
	// seen, so it does not touch an enemy, a wall or a void aura on its way down (`Step`, `Finish`).
	bNextShotDrawsNoGlow = !bGlows;
	ACataclysmProjectile* Shot = Fire(Source, From, Where, BodyRadiusCm, /*InSpeed=*/0.0f, /*InPierce=*/1000,
									  /*bInReturns=*/false, /*InDamagePercent=*/0.0f, ColourTags, /*bInBurns=*/false,
									  /*InBodyMesh=*/nullptr, Seconds);
	bNextShotDrawsNoGlow = false;
	if (!Shot)
	{
		return nullptr;
	}
	Shot->bOnlySeen = true;
	// THE MODEL SIZED BY ITS LONGEST SIDE AND CENTRED ON THE SHOT (`DrawBodyAs`, falling projectiles part 3a). Until then
	// it was scaled by its width and not centred, and the arrow's origin is at one end of it (its bounds run from -1.75
	// to +93.6 cm along X): every falling arrow was drawn reaching up to about 118 cm to one side of its shot. With no
	// model the glowing ball `Fire` laid stays, and the pointing is set either way.
	Shot->DrawBodyAs(Body, BodyRadiusCm, bPointsAlong);
	Shot->EndBurstRadiusCm = 0.0f;
	if (bPointsAlong)
	{
		Shot->SetActorRotation((Where - From).Rotation());
	}
	return Shot;
}

ACataclysmProjectile* ACataclysmProjectile::CircleOnlySeen(AActor* Around, const ACataclysmProjectile& LooksLike,
															float CircleCm, float SecondsPerTurn, float StartYawDegrees)
{
	if (!Around)
	{
		return nullptr;
	}
	const FVector From = Around->GetActorLocation();
	ACataclysmProjectile* Shot = Fire(
		Around, From, From + FRotator(0.0f, StartYawDegrees, 0.0f).Vector() * CircleCm, LooksLike.BodyRadiusCm,
		DefaultBodyRadiusCm, /*InPierce=*/1, /*bInReturns=*/false, /*InDamagePercent=*/0.0f, LooksLike.SkillTags,
		/*bInBurns=*/false, LooksLike.PlaceholderBody ? LooksLike.PlaceholderBody->GetStaticMesh() : nullptr);
	if (Shot)
	{
		Shot->bOnlySeen = true;
		if (Shot->PlaceholderBody && LooksLike.PlaceholderBody)
		{
			CataclysmPlayerFigure::KeptLike(*Shot->PlaceholderBody, *LooksLike.PlaceholderBody);
		}
		Shot->EndBurstRadiusCm = 0.0f;
		Shot->CirclesItsThrower(CircleCm, /*Seconds=*/TNumericLimits<float>::Max(), SecondsPerTurn, StartYawDegrees);
	}
	return Shot;
}

bool ACataclysmProjectile::DrawBodyAs(UStaticMesh* Mesh, float DrawnRadiusCm, bool bPointsAlong, const FQuat& Turn)
{
	// THE POINTING FIRST, mesh or none, so what points does not hang on the art being present. The first step turns it.
	bPointsAlongItsFlight = bPointsAlong;
	if (!PlaceholderBody || !Mesh || DrawnRadiusCm <= 0.0f)
	{
		return false;
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const double Longest = Bounds.BoxExtent.GetMax();
	if (Longest <= UE_SMALL_NUMBER)
	{
		return false;
	}
	const double Scale = DrawnRadiusCm / Longest;
	PlaceholderBody->SetStaticMesh(Mesh);
	PlaceholderBody->SetRelativeTransform(
		FTransform(Turn, -Turn.RotateVector(Bounds.Origin * Scale), FVector(Scale, Scale, Scale)));
	BodyDrawnRadiusCm = DrawnRadiusCm;
	return true;
}

void ACataclysmProjectile::DrawAsAThrownWeapon(UStaticMesh* Mesh, const FTransform& Relative)
{
	if (!PlaceholderBody || !Mesh)
	{
		return;
	}
	PlaceholderBody->SetStaticMesh(Mesh);
	PlaceholderBody->SetRelativeTransform(Relative);
}

void ACataclysmProjectile::FliesHandleFirst()
{
	bFliesHandleFirst = true;
	if (PlaceholderBody)
	{
		PlaceholderBody->SetRelativeTransform(PlaceholderBody->GetRelativeTransform() * FTransform(FQuat(FVector::UpVector, UE_PI)));
	}
}

void ACataclysmProjectile::SpinsAsThrown(float TurnsPerSecond)
{
	SpinTurnsPerSecond = FMath::Max(0.0f, TurnsPerSecond);
	SpinLaid = PlaceholderBody ? PlaceholderBody->GetRelativeTransform() : FTransform::Identity;
	SpinTurnedDegrees = 0.0f;
}

void ACataclysmProjectile::TurnTheSpinningBody(float DeltaSeconds)
{
	if (SpinTurnsPerSecond <= 0.0f || !PlaceholderBody)
	{
		return;
	}
	// THE LAID BODY'S HEAD GOES AHEAD, so half a turn from there the handle does.
	SpinTurnedDegrees = bReturning && bBackHandleFirst ? 180.0f : FMath::Fmod(SpinTurnedDegrees + 360.0f * SpinTurnsPerSecond * DeltaSeconds, 360.0f);
	if (OnItsEdge > 0.0f)
	{
		if (bReturning)
		{
			OnItsEdge = FMath::Max(0.0f, OnItsEdge - DeltaSeconds / TipsOverInSeconds);
		}
		// THE FLAT TURN, STOOD UP ABOUT THE WAY IT FLIES: about its own middle it then turns as a wheel that rolls forward. AND SO LOW THAT ITS
		// LONGEST PART CUTS A LITTLE INTO THE FLOOR.
		constexpr float CutsInCm = 6.0f;
		float FloorZ = static_cast<float>(GetActorLocation().Z);
		CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), GetActorLocation(), FloorZ);
		const UStaticMesh* const Mesh = PlaceholderBody->GetStaticMesh();
		const float LongestCm = Mesh ? static_cast<float>((Mesh->GetBounds().BoxExtent * SpinLaid.GetScale3D().GetAbs()).GetMax()) : 0.0f;
		const float DropCm = bTurnsOverInTheAir ? 0.0f : FMath::Max(0.0f, static_cast<float>(GetActorLocation().Z) - FloorZ - LongestCm + CutsInCm);
		const FTransform Rolled(FQuat(FVector::UpVector, FMath::DegreesToRadians(-SpinTurnedDegrees)));
		const FTransform Stood(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(90.0f * OnItsEdge)), FVector(0.0, 0.0, -DropCm * OnItsEdge));
		PlaceholderBody->SetRelativeTransform(SpinLaid * Rolled * Stood);
		return;
	}
	// THE LAID BODY FIRST, THEN THE TURN about the actor's vertical, which passes through the shot's centre.
	const FTransform Turned(FQuat(FVector::UpVector, FMath::DegreesToRadians(SpinTurnedDegrees)));
	PlaceholderBody->SetRelativeTransform(SpinLaid * Turned);
}

float ACataclysmProjectile::LobFlightSecondsFor(float ApexFraction,
											   float DistanceCm)
{
	// EITHER ONE AT OR BELOW ZERO MEANS THIS IS NOT A LOB, and zero is what
	// `Fire` reads as a flat shot. A skill that states no arc, and a throw with
	// nowhere to go, both arrive here and both get the same answer.
	const float ApexCm = ApexFraction * DistanceCm;
	if (ApexCm <= 0.0f)
	{
		return 0.0f;
	}

	// See the header: a parabola sags `g * t * t / 8` below its own chord, so
	// this is that inverted.
	return FMath::Sqrt(8.0f * ApexCm / LobGravityCmPerSecondSquared);
}

ACataclysmProjectile* ACataclysmProjectile::Fire(
	AActor* Instigator, const FVector& From, const FVector& To, float InRadiusCm,
	float InSpeed, int32 InPierce, bool bInReturns, float InDamagePercent,
	const FGameplayTagContainer& InSkillTags, bool bInBurns,
	UStaticMesh* InBodyMesh, float InFlightSeconds, float InCritChancePercent,
	float InSkillHealthCostPercent, const UGameplayAbility* InFiringSkill, bool bInQuickCast)
{
	UWorld* World = Instigator ? Instigator->GetWorld() : nullptr;
	if (!World || InRadiusCm <= 0.0f)
	{
		return nullptr;
	}
	if (InSpeed <= 0.0f && InFlightSeconds <= 0.0f)
	{
		// A speed of zero is a beam, not a projectile. Infernal Lance is written
		// that way and arrives at once, which the firing skill resolves itself.
		//
		// EITHER ONE WILL DO, because they are two ways of saying how quickly it
		// gets there and a lob is given the second rather than the first. A
		// caller passing neither has said nothing about how it moves.
		return nullptr;
	}

	FVector Along = To - From;
	Along.Z = 0.0f;
	const float RangeCm = Along.Size();
	if (RangeCm <= CataclysmProjectileArrivedWithinCm)
	{
		// Aimed at its own feet, which is what happens with no cursor. There is
		// no path to fly along, so the caller resolves it as a landing instead.
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Instigator;
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACataclysmProjectile* Projectile = World->SpawnActor<ACataclysmProjectile>(
		From, Along.Rotation(), SpawnParams);
	if (!Projectile)
	{
		return nullptr;
	}

	Projectile->StartedAt = From;
	Projectile->FurthestReached = From;
	Projectile->Direction = Along / RangeCm;
	Projectile->RadiusCm = InRadiusCm;
	if (const ACataclysmCharacterBase* const Shooter = Cast<ACataclysmCharacterBase>(Instigator))
	{
		Projectile->ByOrderOf = Shooter->StrikesByOrderOf;
	}

	// REPLACED BELOW FOR A LOB, which works its ground speed out from its
	// flight time instead and does not use InSpeed at all.
	Projectile->SpeedCmPerSecond = InSpeed;
	Projectile->RemainingRangeCm = RangeCm;
	Projectile->bPierces = InPierce > 0;
	Projectile->PiercesLeft = FMath::Max(0, InPierce);

	// THE LOB, AND IT IS OFF UNLESS ASKED FOR. Issue #459. Direction above is
	// already flattened, so a projectile with no flight time flies exactly the
	// path it flew before this existed and every player skill is untouched.
	//
	// THE TWO HEIGHTS ARE KEPT BECAUSE A LOB HAS TO LAND SOMEWHERE. A straight
	// shot ignores the height difference between where it was fired and what it
	// was fired at, which is right for something travelling flat. One that
	// lobs has to end at the height it was aimed at, or the Brute's rock would
	// finish its parabola in the air at hand height.
	Projectile->FlightSeconds = FMath::Max(0.0f, InFlightSeconds);
	Projectile->TotalRangeCm = RangeCm;
	Projectile->LaunchZ = From.Z;
	Projectile->LandingZ = InFlightSeconds > 0.0f ? To.Z : From.Z;

	if (Projectile->FlightSeconds > 0.0f)
	{
		// THE WHOLE OF THE BALLISTIC SOLVE, AND IT IS TWO LINES. Issue #465.
		// Given two ends, a gravity and a time, the launch velocity is
		// `(delta - 0.5 * g * t * t) / t`. Unreal solves the same problem the
		// same way in UGameplayStatics::SuggestProjectileVelocity_MovingTarget,
		// at GameplayStatics.cpp:3140 in 5.8; it is not called here only
		// because that function insists on a live AActor* to aim at and this
		// aims at a point on the ground.
		//
		// SPLIT INTO THE TWO PARTS THIS CLASS ACTUALLY USES. The horizontal
		// part is a constant speed, which is what Step advances by. The
		// vertical part is folded into ApexHeightCm, because the height at any
		// point is worked out from the distance covered rather than integrated
		// step by step -- see ArcHeightAfter.
		Projectile->SpeedCmPerSecond = RangeCm / Projectile->FlightSeconds;

		// HOW FAR A PARABOLA SAGS BELOW ITS OWN CHORD, which over a flight of
		// t seconds is `g * t * t / 8` at the midpoint whatever the two ends
		// are. That makes the apex a function of the time alone: two lobs of
		// different lengths taking the same time rise the same height above
		// their chords.
		Projectile->ApexHeightCm = LobGravityCmPerSecondSquared
			* Projectile->FlightSeconds * Projectile->FlightSeconds / 8.0f;
	}
	else
	{
		Projectile->ApexHeightCm = 0.0f;
	}

	// A piercing skill's Radius is the half-width of the line it hits along, so
	// for one of those the flying object IS that wide. One that does not pierce
	// has a Radius that means the blast where it stops, so the object gets the
	// standard body width instead. See the comments on both fields.
	Projectile->BodyRadiusCm =
		Projectile->bPierces ? InRadiusCm : DefaultBodyRadiusCm;

	// SIZED TO WHAT IT ACTUALLY HITS WITH, so what the player sees and what the
	// sweep uses are the same width rather than two numbers that can disagree.
	// SetBodyMesh does both the swap and the sizing; a null mesh sizes the
	// placeholder sphere the constructor already put there.
	Projectile->SetBodyMesh(InBodyMesh);

	Projectile->bWillReturn = bInReturns;
	Projectile->DamagePercent = InDamagePercent;
	Projectile->SkillTags = InSkillTags;
	Projectile->CritChancePercent = InCritChancePercent;
	Projectile->SkillHealthCostPercent = InSkillHealthCostPercent;
	Projectile->FiringSkill = InFiringSkill;
	// AND ITS ROW, read now, while the skill is there. Issue #2764, slice 2a: see `FiringSkillRow`.
	Projectile->FiringSkillRow = UCataclysmSkillLevels::RowThatLevels(InFiringSkill);

	// AND WHAT THAT USE SPENT FROM NEXT-USE CHARGES, copied now for the reason
	// the figures above are: the next use writes the skill's own copy before
	// this one lands. Issue #1833, phase 2.
	if (const UCataclysmSkillTemplate* Firing =
			Cast<const UCataclysmSkillTemplate>(InFiringSkill))
	{
		Projectile->SpentIncreasePercent = Firing->LastNextUseIncreasePercent;
		Projectile->SpentMoreMultiplier = Firing->LastNextUseMoreMultiplier;

		// AND WHETHER IT STRIKES AN AREA, and one half as wide, for the Singularity's choices (2026-12-22).
		Projectile->bStrikesAnArea = Firing->StrikesAnArea();
		Projectile->bHalfAsWide = Firing->StrikesHalfAsWide();

		// AND THE AILMENT ITS ROW STATES, read off the firing skill here rather than added to the argument list above,
		// so every shot `UCataclysmProjectileSkill::FireOneOfTheUse` fires carries it without being told. Issue #2580, [N1].
		Projectile->StatedAilment = Firing->Params.Ailment;
		// AND ITS CHANCE AND MAGNITUDE, so the shot lays it as the skill's other blows do. Issue #3098.
		Projectile->StatedAilmentChancePercent = Firing->Params.AilmentChancePercent;
		Projectile->StatedAilmentMagnitude = Firing->Params.AilmentMagnitude;

		// AND THE SHARE OF ARMOUR ITS ROW'S BLOWS IGNORE, read the same way and for the same reason: the War Crossbow's
		// Armor Piercing Bolt (issue #2972, slice WS4a, `ArmourIgnored`). Nought for every other row.
		Projectile->ArmourIgnoredPercent = Firing->Params.ArmourIgnoredPercent;

		// AND WHETHER ITS BURST PULLS TO ITS OWN MIDDLE, read now: the row may be off by the time it bursts.
		Projectile->bPullsToWhereItBursts =
			Firing->FromWornRows(UCataclysmSkillTemplate::PullsToWhereItBurstsStat) > 0.0f;

		// AND THE USE THAT FIRED IT, for "Each of your skills hits at most one enemy per use" (D1-1). See `UseNumber`.
		Projectile->UseNumber = Firing->UseNumber;
		// AND THE REST OF WHAT THAT USE HOLDS FOR ITS BLOWS (2026-12-30). See `FiguresOfItsUse`.
		Projectile->FiguresOfItsUse = MakeShared<const FCataclysmUseFigures>(Firing->FiguresOfThisUse());

		// AND THE SKILL'S RANGE WITH ITS INCREASES, read now while the use is live, for the line `Finish` logs: a shot
		// given less than this was sent short of its skill's range. The owner's report of 2026-12-02.
		Projectile->ScaledRangeAtFireCm = Firing->ScaledRangeCm();

		// AND WHETHER ITS END BURST MAY STRIKE AGAIN WHAT IT PIERCED, the shotgun stat asked of the firing skill now.
		Projectile->bEndBurstStrikesAgain = Firing->CanShotgun();

		// AND WHETHER THE GADGET THAT CASTS THIS USE SHOOTS THROUGH WALLS (Combat Engineer, 2026-12-21). HERE AND NOT WHERE
		// EACH SKILL FIRES, so every shot a cast makes is one, a thrown weapon's and a blade's included.
		const ACataclysmMinion* const CastByAGadget = Cast<const ACataclysmMinion>(Firing->FreeRepeatCastBy.Get());
		Projectile->bPassesThroughWalls = CastByAGadget && CastByAGadget->ShotsPassThroughWalls();
	}

	// AND A MACHINE'S OWN BOLT, WHICH THE MACHINE FIRES WITH NO SKILL.
	if (const ACataclysmMinion* const Machine = Cast<const ACataclysmMinion>(Instigator))
	{
		Projectile->bPassesThroughWalls = Machine->ShotsPassThroughWalls();
	}

	// AND ITS END BURST, asked of the firer with the tags it was fired with, now while the use is live, as the figures
	// above are. Only a piercing shot reads it (`Finish`). Nought and 100 for a firer with no stat line, a creature's.
	if (const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Instigator)))
	{
		// AS WIDE AS THE SKILL'S AREA OF EFFECT MAKES IT, as every other circle a skill strikes (2026-12-23).
		const UCataclysmSkillTemplate* const Its = Cast<const UCataclysmSkillTemplate>(InFiringSkill);
		Projectile->EndBurstRadiusCm =
			FMath::Max(0.0f, Asking->StatForSkill(FName(EndBurstMetresStat), InSkillTags, 0.0f)) * 100.0f
			* (Its ? Its->AreaOfEffectMultiplier() : 1.0f);
		Projectile->EndBurstDamagePercent =
			FMath::Max(0.0f, Asking->StatForSkill(FName(EndBurstDamageStat), InSkillTags, 100.0f));

		// AND LENS, asked here so that it is true of every projectile this character fires (2026-12-22).
		Projectile->SeeksTheCrowdWithinCm =
			FMath::Max(0.0f, Asking->StatForSkill(FName(SeeksTheCrowdMetresStat), InSkillTags, 0.0f)) * 100.0f;
		Projectile->bPassesThroughStaggered = Projectile->SeeksTheCrowdWithinCm > 0.0f;
	}
	Projectile->bBurns = bInBurns;

	// BEFORE THE EFFECT, which draws a quick cast differently. Issue #2808.
	Projectile->bQuickCast = bInQuickCast;

	// LAST, AND THE ORDER MATTERS. The effect reads BodyRadiusCm for its size
	// and the firer for its colour, and the firer is the actor's Owner, which
	// SpawnActor set above. Attaching it any earlier would size every projectile
	// at the clamped minimum and colour every one of them white.
	//
	// ITS RETURN VALUE IS DELIBERATELY DROPPED. Null is the ordinary answer past
	// the effect type's cull distance, outside the view frustum, beyond twenty
	// live instances, and in every automation test, which runs with -nullrhi.
	// None of those is a reason not to fire the projectile.
	//
	// NOT FOR A SHOT `FallOnto` WAS ASKED TO DRAW WITHOUT ONE: a massed volley's arrow, the model alone.
	if (!bNextShotDrawsNoGlow)
	{
		// AN ATTACK OF A CREATURE THAT HAS A LOOK OF ITS OWN IS DRAWN WITH THAT INSTEAD.
		if (!FCataclysmEnemyVisuals::BeginShot(*Projectile))
		{
			UCataclysmProjectileEffect::AttachTo(Projectile);
		}
		Projectile->bAskedForAGlow = true;
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("A projectile left %s at %.0f cm/s for %.0f cm, piercing %d."),
		*GetNameSafe(Instigator), InSpeed, RangeCm, InPierce);

	return Projectile;
}

void ACataclysmProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Step(DeltaSeconds);
}

void ACataclysmProjectile::IsDrawnFrom(const FVector& World, float WithinCm)
{
	DrawnFromWhere = GetActorLocation();
	DrawnBesideAtFirst = World - DrawnFromWhere;
	DrawnInWithinCm = FMath::Max(1.0f, WithinCm);
	DrawBesideItsLine();
}

FVector ACataclysmProjectile::DrawnBesideBy() const
{
	const double Flown = DrawnInWithinCm > 0.0f ? FVector::Dist(DrawnFromWhere, GetActorLocation()) / DrawnInWithinCm : 1.0;
	return DrawnBesideAtFirst * FMath::Clamp(1.0 - Flown, 0.0, 1.0);
}

void ACataclysmProjectile::DrawBesideItsLine()
{
	if (DrawnInWithinCm <= 0.0f)
	{
		return;
	}
	const FVector Beside = DrawnBesideBy();
	// AS THE SHOT SEES IT, which turns towards its target as it flies.
	const FVector Now = Anchor->GetComponentTransform().InverseTransformVector(Beside);
	// WHATEVER HANGS ON IT, what was hung there later included. NOT A CREATURE'S OWN LOOK, which begins in the hand or at the barrel
	// itself and joins the shot's line itself: it would stand twice as far away.
	for (USceneComponent* const Each : Anchor->GetAttachChildren())
	{
		if (Each && !Each->IsA<UCataclysmEnemyShotLook>())
		{
			FVector& Moved = MovedBeside.FindOrAdd(Each, FVector::ZeroVector);
			Each->SetRelativeLocation(Each->GetRelativeLocation() + Now - Moved);
			Moved = Now;
		}
	}
	if (Beside.IsZero())
	{
		DrawnInWithinCm = 0.0f;
	}
}

bool ACataclysmProjectile::Step(float DeltaSeconds)
{
	if (bFinished || DeltaSeconds <= 0.0f)
	{
		return false;
	}

	// A THROWN WEAPON THAT SPINS turns on, as long as it flies. Nothing for every other shot.
	TurnTheSpinningBody(DeltaSeconds);
	DrawBesideItsLine();

	// ONE THAT HANGS WHERE IT STOPPED waits out its seconds there and then bursts (Dark Star, VOI-GS-S-2, 2026-12-23).
	if (IsHanging())
	{
		HangSecondsLeft -= DeltaSeconds;
		if (HangSecondsLeft <= 0.0f)
		{
			Finish();
		}
		return !bFinished;
	}

	// A SHOT THAT CIRCLES ITS THROWER moves round the thrower and nowhere else: none of the turning, range or walls below
	// is asked of it. Skirmish's skill enchantment, WAR-SW-S-2, 2026-12-13.
	if (bCircles)
	{
		return StepRoundItsThrower(DeltaSeconds);
	}

	// A long frame is taken as several steps rather than one, so that what a
	// projectile passes through, it passes through in order. See
	// CataclysmProjectileLongestStepSeconds.
	float SecondsLeft = DeltaSeconds;
	while (SecondsLeft > 0.0f && !bFinished)
	{
		const float ThisStep =
			FMath::Min(SecondsLeft, CataclysmProjectileLongestStepSeconds);
		SecondsLeft -= ThisStep;

		const FVector Previous = GetActorLocation();

		// A PULLING ZONE TURNS THE FLIGHT FIRST, so this sub-step already travels the turned way. Singularity Wells.
		TurnTowardAPull(Previous, ThisStep);

		// AND A CURSED ENEMY IT SEEKS TURNS IT AFTER, each by its own figure. Malefice's skill enchantment, DEM-WND-H-6.
		TurnTowardWhatItSeeks(Previous, ThisStep);

		// AND A MACHINE'S MAIN BOLT TURNS TOWARD THE ENEMY IT WAS FIRED AT, wholly, so a target that moves is reached.
		// Ballista's fan, 2026-12-10 (J2).
		TurnTowardItsMachinesTarget(Previous);

		// AND A SHOT GIVEN ONE ENEMY TURNS TOWARD IT, wholly, as a machine's bolt does. Gallows Chain's skill
		// enchantment, DTH-WHP-S-7, 2026-12-12.
		TurnTowardTheOnlyEnemy(Previous);

		// AND A SHOT ON ITS WAY BACK TURNS TOWARD THE HAND THAT THREW IT, wherever that now is. 2026-12-12.
		TurnTowardWhereItReturns(Previous);

		// THE SPEED IS ACROSS THE GROUND, AND IT IS THE SAME AT EVERY POINT OF
		// THE FLIGHT. Issue #465. That is the whole of what makes this
		// projectile motion rather than a shape being traced out: gravity acts
		// downward and nothing acts sideways, so the horizontal component of a
		// thrown object's velocity never changes and only the vertical one
		// does. `SpeedCmPerSecond` is already that number for both kinds of
		// shot -- given directly for a flat one, worked out from the flight
		// time in Fire for a lob.
		//
		// WHAT THIS REPLACED. #462 divided the step by `sqrt(1 + slope*slope)`
		// to hold the speed THROUGH THE AIR constant. That made the distance
		// flown correct and the distribution of it wrong: a steep part of the
		// path bought less ground than a shallow one, so the rock crossed most
		// of the way early and then sank onto the marker at 62% of the ground
		// speed it started with. The project owner reported it as throwing fast
		// and then dropping slowly.
		const float WantedCm =
			FMath::Min(SpeedCmPerSecond * ThisStep, RemainingRangeCm);

		FVector Wanted = Previous + Direction * WantedCm;

		// THE HEIGHT IS SET, NOT ADDED TO. Direction is flat, so the horizontal
		// part of the step above is the whole of the travel and an arcing
		// projectile's height is a function of how far along it is rather than
		// of where it was last frame. Working from the previous height instead
		// would accumulate every rounding error of the flight.
		//
		// ArcHeightAfter returns the launch height unchanged when nothing asked
		// for an arc, so this line does nothing at all to a straight shot.
		Wanted.Z = ArcHeightAfter(TotalRangeCm - RemainingRangeCm + WantedCm);

		// WORLD GEOMETRY FIRST, and only then who was standing there. A wall
		// between the caster and an enemy behind it has to stop the projectile
		// at the wall, so the sweep for enemies runs over the part of the step
		// that actually happened rather than the part that was asked for.
		// A SHOT THAT IS ONLY SEEN IS NOT STOPPED BY A WALL OR A ROOF on its way down: it lands where the attack it
		// shows strikes (`FallOnto`).
		const FVector Reached = bOnlySeen ? Wanted : TraceStep(Previous, Wanted);

		SetActorLocation(Reached);

		// AND THE FIRER IT CARRIES GOES THE SAME WAY ALONG THE GROUND, on the way out (Emberhurl's skill enchantment,
		// DEM-GAX-S-1, 2026-12-14). See `CarryItsFirer`.
		if (Carried.IsValid() && !bReturning)
		{
			CarryBy(Reached - Previous);
		}

		// AND AN ARROW POINTS ALONG ITS FLIGHT, nose down as it falls (`FallOnto`'s `bPointsAlong`).
		if (bPointsAlongItsFlight && !(Reached - Previous).IsNearlyZero())
		{
			SetActorRotation((Reached - Previous).Rotation());
		}

		// THE HORIZONTAL DISTANCE, NOT THE DISTANCE THROUGH THE AIR. The range
		// a projectile is given is a distance across the ground -- the Brute's
		// rock reaches ten metres, meaning ten metres away, not ten metres of
		// flight. An arc is longer through the air than across the ground, so
		// counting the flown distance would land it short by the difference.
		//
		// IT CHANGES NOTHING FOR A STRAIGHT SHOT, because Direction is flattened
		// for every projectile, so its two distances are the same number.
		// Cataclysm.Skills.AStraightProjectileStillTravelsItsWholeRange is what
		// says so.
		RemainingRangeCm -= FVector::Dist2D(Previous, Reached);

		// Tracked as it goes, so that a projectile which turns round still
		// knows how far out it got, and by which way it went and came. That is
		// what the burning ground it leaves is measured along.
		NoteStep(Previous, Reached);

		// ORBIT BEFORE ANY HIT, and before a void aura's chance: it catches without one (2026-12-22). It has ended the shot.
		if (!bOnlySeen && UCataclysmOrbit::Catches(*this, Previous, Reached))
		{
			return false;
		}

		// A VOID AURA BEFORE ANY HIT, so a shot it consumes on this step strikes nothing. The Null Emperor ten-piece.
		if (!bOnlySeen && TakenByAVoidAura(Previous, Reached))
		{
			return false;
		}

		if ((!bOnlySeen && HitAlongStep(Previous, Reached)) || bFinished)
		{
			// Stopped on an enemy, or ran out of pierces part way through.
			StopReason = SentBackBy.IsValid() ? CataclysmProjectileStopReasons::SentBack
				: bPierces ? CataclysmProjectileStopReasons::OutOfPierces : CataclysmProjectileStopReasons::StruckAnEnemy;
			Finish();
			return false;
		}
		if (bBlockedByGeometry)
		{
			StopReason = CataclysmProjectileStopReasons::Blocked;
			Finish();
			return false;
		}
		if (RemainingRangeCm <= CataclysmProjectileArrivedWithinCm)
		{
			// A SKIPPING SHOT HAS COME DOWN (WAR-AXE-S-4): it strikes round the landing and, with landings left and no
			// wall in the way, is lobbed on again; otherwise it ends there, with the reason `LandAndSkipOn` gave. See
			// `SkipsAlongTheGround`.
			if (SkipLandingsLeft > 0)
			{
				if (LandAndSkipOn())
				{
					continue;
				}
				Finish();
				return false;
			}
			if (bWillReturn && !bReturning)
			{
				BeginReturn();
				continue;
			}
			// A GLANCING THROW THAT RAN OUT OF ENEMIES ARRIVES HERE TOO, its range set to nothing, and has already said
			// so; only a flight nothing else ended is named by where it got to.
			if (!bEndedByItsLastGlance || bReturning)
			{
				StopReason = bReturning ? CataclysmProjectileStopReasons::CameBack
										: CataclysmProjectileStopReasons::EndOfRange;
			}
			Finish();
			return false;
		}
	}

	return !bFinished;
}

namespace
{
	/**
	 * How far `Point` stands from the nearest stretch of `Path`, along the ground, in centimetres.
	 */
	double CataclysmProjectileOffThePathCm(const FVector& Point, const TArray<FVector>& Path)
	{
		double NearestCm = TNumericLimits<double>::Max();
		for (int32 Index = 1; Index < Path.Num(); ++Index)
		{
			NearestCm = FMath::Min(NearestCm,
				static_cast<double>(FMath::PointDistToSegment(FVector(Point.X, Point.Y, 0.0f),
															  FVector(Path[Index - 1].X, Path[Index - 1].Y, 0.0f),
															  FVector(Path[Index].X, Path[Index].Y, 0.0f))));
		}
		return NearestCm;
	}

	/**
	 * The fewest of `Whole`'s points whose path keeps every one of them within `ToleranceCm`, by Ramer, Douglas and
	 * Peucker's rule: between two kept points, the one furthest from the line that joins them is kept when it stands
	 * further off than that. Worked from a list of stretches still to look at, and not by calling itself, so a long
	 * flight cannot use up the stack.
	 */
	TArray<FVector> CataclysmProjectileFewestCorners(const TArray<FVector>& Whole, float ToleranceCm)
	{
		TArray<bool> Kept;
		Kept.Init(false, Whole.Num());
		Kept[0] = true;
		Kept.Last() = true;
		TArray<TPair<int32, int32>> Stretches;
		Stretches.Emplace(0, Whole.Num() - 1);
		while (!Stretches.IsEmpty())
		{
			const TPair<int32, int32> Stretch = Stretches.Pop();
			const TArray<FVector> Line = {Whole[Stretch.Key], Whole[Stretch.Value]};
			int32 Furthest = INDEX_NONE;
			double FurthestOffCm = ToleranceCm;
			for (int32 Index = Stretch.Key + 1; Index < Stretch.Value; ++Index)
			{
				const double OffCm = CataclysmProjectileOffThePathCm(Whole[Index], Line);
				if (OffCm > FurthestOffCm)
				{
					FurthestOffCm = OffCm;
					Furthest = Index;
				}
			}
			if (Furthest != INDEX_NONE)
			{
				Kept[Furthest] = true;
				Stretches.Emplace(Stretch.Key, Furthest);
				Stretches.Emplace(Furthest, Stretch.Value);
			}
		}

		TArray<FVector> Path;
		for (int32 Index = 0; Index < Whole.Num(); ++Index)
		{
			if (Kept[Index])
			{
				Path.Add(Whole[Index]);
			}
		}
		return Path;
	}
}

void ACataclysmProjectile::NoteStep(const FVector& From, const FVector& To)
{
	const FVector Way = FVector(To.X - From.X, To.Y - From.Y, 0.0f).GetSafeNormal();
	if (!Way.IsNearlyZero())
	{
		// A CORNER WHERE THIS STEP GOES ANOTHER WAY THAN THE LAST. The first step of all is no corner: there is no way
		// before it. AND WHERE THE WAY BACK BEGINS, whichever way that goes: a thrower who has got ahead of the shot on
		// its own line is reached by flying on.
		if ((bReturning && CornersBack.IsEmpty())
			|| (!LastStepsWay.IsNearlyZero() && !Way.Equals(LastStepsWay, UE_KINDA_SMALL_NUMBER)))
		{
			(bReturning ? CornersBack : CornersOut).Add(From);
		}
		LastStepsWay = Way;
	}
	(bReturning ? ReachedComingBack : FurthestReached) = To;
}

TArray<FVector> ACataclysmProjectile::PathFlown() const
{
	TArray<FVector> Whole = {StartedAt};
	Whole.Append(CornersOut);
	Whole.Add(FurthestReached);
	TArray<FVector> Path = CataclysmProjectileFewestCorners(Whole, PathToleranceCm);

	// `CornersBack` BEGINS WHERE IT TURNED ROUND, so with none it has not taken a step back.
	if (CornersBack.IsEmpty())
	{
		return Path;
	}
	TArray<FVector> WholeBack = {FurthestReached};
	WholeBack.Append(CornersBack);
	WholeBack.Add(ReachedComingBack);
	const TArray<FVector> Back = CataclysmProjectileFewestCorners(WholeBack, PathToleranceCm);

	// THE SAME WAY BACK AS OUT, when every corner of the one stands on the other and every corner of the other on the
	// one. Both are asked: a throw that glanced comes back along a line whose two ends stand on the way out and whose
	// middle does not.
	const auto StandsOn = [](const TArray<FVector>& These, const TArray<FVector>& That)
	{
		return !These.ContainsByPredicate([&That](const FVector& Point)
		{
			return CataclysmProjectileOffThePathCm(Point, That) > PathToleranceCm;
		});
	};
	if (!StandsOn(Back, Path) || !StandsOn(Path, Back))
	{
		for (int32 Index = 1; Index < Back.Num(); ++Index)
		{
			Path.Add(Back[Index]);
		}
	}
	return Path;
}

TArray<AActor*> ACataclysmProjectile::EnemiesItSplitFrom() const
{
	TSet<AActor*> Struck;
	for (const TSet<TWeakObjectPtr<AActor>>* Record : {&AlreadyHit, &StruckWhereItStopped})
	{
		for (const TWeakObjectPtr<AActor>& One : *Record)
		{
			AActor* Alive = One.Get();
			if (IsValid(Alive))
			{
				Struck.Add(Alive);
			}
		}
	}
	return Struck.Array();
}

void ACataclysmProjectile::CarriesWhatWasFiredWith(const ACataclysmProjectile& Parent)
{
	// WHAT ITS PARENT DEALT, AS ITS PARENT WAS FIRED: no reduction (judgement D; the sentence states none, and Path of
	// Exile 1 states none for fork). Copied from the parent and not read off the skill, because the skill's own figures
	// may already belong to a later use by the time a shot splits. Each split sword counts its own landed contacts for
	// `projectile_later_hit_damage` from nought, as any projectile does.
	DamagePercent = Parent.DamagePercent;
	CritChancePercent = Parent.CritChancePercent;
	SkillHealthCostPercent = Parent.SkillHealthCostPercent;
	SpentIncreasePercent = Parent.SpentIncreasePercent;
	SpentMoreMultiplier = Parent.SpentMoreMultiplier;
	bStrikesAnArea = Parent.bStrikesAnArea;
	bHalfAsWide = Parent.bHalfAsWide;
	bStrikesFromAPoint = Parent.bStrikesFromAPoint;
	StrikesFromPoint = Parent.StrikesFromPoint;
	StartedFrom = Parent.StartedFrom;
	CastBy = Parent.CastBy;
	bPassesThroughWalls = Parent.bPassesThroughWalls;
	// AND OF THE SAME USE, for "one enemy per use" (D1-1) and for the cast of a gadget's volley its parent was: `Fire` gave it
	// the number of the skill's use now, which for a basic attack is often the next one (2026-12-21).
	UseNumber = Parent.UseNumber;
	FiguresOfItsUse = Parent.FiguresOfItsUse;
	// AND ITS FINISH SAYS AS LITTLE OF THE USE THAT RUNS THEN as its parent's did (2026-12-30).
	bItsUseIsOver = Parent.bItsUseIsOver;
	HitFervourStatedInItsUse = Parent.HitFervourStatedInItsUse;
	bPaidManaOnHit = Parent.bPaidManaOnHit;
}

FCataclysmUseFigures ACataclysmProjectile::FiguresItCarries() const
{
	FCataclysmUseFigures Figures = FiguresOfItsUse.IsValid() ? *FiguresOfItsUse : FCataclysmUseFigures();
	Figures.UseNumber = UseNumber;
	Figures.IncreasePercent = SpentIncreasePercent;
	Figures.MoreMultiplier = SpentMoreMultiplier;
	Figures.HealthCostPercent = SkillHealthCostPercent;
	return Figures;
}

void ACataclysmProjectile::BeginsAsALanceDrivenBy(const ACataclysmProjectile& Parent, bool bMayStrikeWhomItStruck)
{
	CarriesWhatWasFiredWith(Parent);
	bDetonatesNoMinions = true;
	if (!bMayStrikeWhomItStruck)
	{
		for (AActor* Struck : Parent.EnemiesItSplitFrom())
		{
			NeverStrikes.Add(Struck);
		}
	}
}

void ACataclysmProjectile::BeginsAsASplitOf(const ACataclysmProjectile& Parent)
{
	bIsASplitSword = true;
	SplitsInto = 0;
	SplintersAtEndInto = 0;

	// IT DOES NOT RETURN. The forks replace the original, as in Path of Exile (judgement A), and a split sword's own start
	// is where it split, not the hand.
	bWillReturn = false;

	CarriesWhatWasFiredWith(Parent);

	// A SHARD DEALS ITS ROW'S SHARE OF WHAT ITS PARENT DEALT, AND DETONATES NOTHING (Marrow Lance's skill enchantment,
	// DTH-STF-H-3, 2026-12-14): "each dealing 40% of its damage".
	if (Parent.bSplintersWhereItEnds)
	{
		DamagePercent = Parent.DamagePercent * FMath::Max(0.0f, Parent.SplinterDamagePercent) / 100.0f;
		bDetonatesNoMinions = true;
	}

	// A BOUNCE CARRIES ONE BOUNCE FEWER, AND NEVER STRIKES WHAT ANY EARLIER VIAL OF ITS THROW STRUCK (DTH-FST-S-2,
	// 2026-12-14); a fork or a shard does not bounce.
	BreakBounces = Parent.bBouncesOnWhereItBroke ? FMath::Max(0, Parent.BreakBounces - 1) : 0;
	BreakBounceCm = Parent.BreakBounceCm;
	BounceNumber = Parent.bBouncesOnWhereItBroke ? Parent.BounceNumber + 1 : 0;
	if (Parent.bBouncesOnWhereItBroke)
	{
		for (const TWeakObjectPtr<AActor>& Earlier : Parent.NeverStrikes)
		{
			NeverStrikes.Add(Earlier);
		}
	}

	// AND NEVER WHAT ITS PARENT STRUCK, whatever else this shot may strike again (judgement C).
	const TArray<AActor*> StruckByParent = Parent.EnemiesItSplitFrom();
	for (int32 Index = 0; Index < StruckByParent.Num(); ++Index)
	{
		NeverStrikes.Add(StruckByParent[Index]);
	}
}

TArray<AActor*> ACataclysmProjectile::StruckEnemies() const
{
	TArray<AActor*> Struck;
	Struck.Reserve(AlreadyHit.Num());
	for (const TWeakObjectPtr<AActor>& One : AlreadyHit)
	{
		// HELD WEAKLY, because an enemy the bolt killed on its way through is
		// gone by the time anything asks. Dropping it here is why a caller does
		// not have to check.
		AActor* Alive = One.Get();
		if (IsValid(Alive))
		{
			Struck.Add(Alive);
		}
	}
	return Struck;
}

AActor* ACataclysmProjectile::EndedOn() const
{
	if (AActor* const Caught = NearestItsBurstLandedOn.Get())
	{
		return Caught;
	}
	const bool bATouchEndedIt = !bReturning && (bEndedByItsLastGlance || StopReason == CataclysmProjectileStopReasons::OutOfPierces);
	return bATouchEndedIt ? LastTouchedEnemy.Get() : nullptr;
}

float ACataclysmProjectile::ArcHeightAfter(float HorizontalTravelledCm) const
{
	if (ApexHeightCm <= 0.0f || TotalRangeCm <= 0.0f)
	{
		// Not lobbing. Whatever height it was fired at, it keeps, which is what
		// this class did for every projectile before issue #459.
		return LaunchZ;
	}

	const float Along = FMath::Clamp(HorizontalTravelledCm / TotalRangeCm,
									 0.0f, 1.0f);

	// THE STRAIGHT LINE BETWEEN THE TWO ENDS, PLUS A PARABOLA ON TOP OF IT.
	// 4 * t * (1 - t) is zero at both ends and one in the middle, so the
	// parabola adds nothing at the launch or the landing and the full apex
	// halfway along. Splitting it this way is what lets the rock be thrown from
	// a hand well above the ground and still finish at the height it was aimed
	// at, rather than the arc being measured from one end.
	//
	// AND IT IS EXACTLY `z0 + vz*t - g*t*t/2`, WRITTEN IN THE OTHER VARIABLE.
	// Issue #465. Substituting a constant horizontal speed into the textbook
	// height-against-time turns it into this height-against-distance, with
	// ApexHeightCm standing for `g * flight * flight / 8`. So this line was
	// already real projectile motion before #465 and stayed unchanged by it;
	// what changed is that the projectile now walks it at a constant ground
	// speed, which is the other half of what makes a trajectory ballistic.
	const float Straight = FMath::Lerp(LaunchZ, LandingZ, Along);
	return Straight + ApexHeightCm * 4.0f * Along * (1.0f - Along);
}

FVector ACataclysmProjectile::TraceStep(const FVector& From, const FVector& To)
{
	// NOR FOR A SHOT THAT PASSES THROUGH WALLS, which meets none (`bPassesThroughWalls`).
	UWorld* World = GetWorld();
	if (!World || bPassesThroughWalls)
	{
		return To;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmProjectileFlight),
								/*bInTraceComplex=*/false);
	Query.AddIgnoredActor(this);
	if (AActor* Firer = GetOwner())
	{
		Query.AddIgnoredActor(Firer);
		// AND A RING OF WALL ITS FIRER'S SIDE RAISED, which holds the enemy side only (Upthrust's ring, DEM-HAM-S-2,
		// ruled 2026-12-13, Q18): the player's shots, and their minions', fly out through it. An enemy's are stopped.
		Query.AddIgnoredActors(ACataclysmTerrain::RingsThatLetThrough(World, Firer));
	}

	// THE VISIBILITY CHANNEL, because it is the one that answers "does something
	// solid stand between these two points". Pawns deliberately do not block it,
	// so one character never counts as cover for the character behind them: who
	// a projectile passes through is decided by Pierce, not by collision.
	FHitResult Blocked;
	if (World->LineTraceSingleByChannel(Blocked, From, To, ECC_Visibility, Query))
	{
		bBlockedByGeometry = true;
		BlockedBy = Blocked.GetActor();
		return Blocked.ImpactPoint;
	}
	return To;
}

bool ACataclysmProjectile::HitAlongStep(const FVector& Previous,
										const FVector& Current)
{
	AActor* Firer = GetOwner();
	if (!Firer)
	{
		return false;
	}

	// A SHOT THAT STRIKES ONLY WHERE IT LANDS PASSES OVER EVERY ENEMY ON ITS WAY: Infernal Plunge's thrown greataxe
	// (DEM-GAX-M-6, 2026-12-13). Its blast in `Finish` does all its striking.
	if (bStrikesOnlyWhereItLands)
	{
		return false;
	}

	// THE CAPSULE FROM WHERE IT WAS TO WHERE IT IS, not a sphere at where it is.
	// That is the volume the projectile actually swept, so nothing thin enough
	// to sit between two steps is missed. FindEnemiesInLine returns them sorted
	// from the start of the segment, which is the order the projectile reached
	// them and therefore the order a non-piercing one must consider them in.
	const TArray<AActor*> Along = UCataclysmTargeting::FindEnemiesInLine(
		GetWorld(), Firer, Previous, Current, BodyRadiusCm);

	for (AActor* Target : Along)
	{
		if (AlreadyHit.Contains(Target))
		{
			continue;
		}

		// WHAT THE PROJECTILE THIS ONE WAS SPLIT FROM STRUCK, which it passes through as if it were not there: it does not
		// strike it, stop at it or glance from it. Ruled by the coordinating session 2026-12-09 (judgement C): a split
		// sword starts inside the enemy it split from and would otherwise strike it at once. Empty for every other shot.
		if (NeverStrikes.Contains(Target))
		{
			continue;
		}

		// AND ANY BUT THE ONE ENEMY A HOOKING SHOT WAS GIVEN, passed through the same way. Gallows Chain's skill
		// enchantment, DTH-WHP-S-7, 2026-12-12: "passing over the others".
		if (PassesOver(Target))
		{
			continue;
		}

		// ANOTHER PROJECTILE OF THE SAME USE HAS LANDED ON THIS ONE, so this one passes through it: it does not
		// strike it, stop at it or glance from it, and does not count it as hit. Ruled 2026-10-12. Never true for a
		// projectile fired alone. See `JoinsAUse`.
		if (WasLandedOnByAnotherOfItsUse(Target))
		{
			continue;
		}

		// SENT BACK BY THE ONE IT REACHED, BEFORE IT STRIKES ANYTHING: it ends here with no hit and no burst, and they have
		// fired what goes back. The War Cataclysm's boss in its Deflect stance (`ACataclysmCharacterBase::SendsBackAShot`).
		if (ACataclysmCharacterBase* Reached = Cast<ACataclysmCharacterBase>(Target);
			Reached && !bIsAMachinesBolt && Reached->SendsBackAShot(*this))
		{
			SentBackBy = Target;
			bDetonatesWhenItStops = false;
			bSplitsWhereItStops = false;
			bWillReturn = false;
			return true;
		}

		// A MACHINE'S BOLT LANDS ITS MACHINE'S BLOW, ON ONE ENEMY, AND STOPS. Ballista's fan, 2026-12-10. The main bolt
		// passes through every enemy but the one it was fired at (J1); an extra bolt strikes the first it meets (J3).
		if (bIsAMachinesBolt)
		{
			// A MAIN BOLT WHOSE TARGET IS GONE strikes nothing: no enemy is its target any more.
			if (bMachineBoltHasATarget && Target != MachineAimedAt.Get())
			{
				continue;
			}
			AlreadyHit.Add(Target);
			LastTouchedEnemy = Target;
			StrikeAsAMachinesBolt(Target);
			// STOPPED ON AN ENEMY: `Step` names it so and finishes it, with no blast (`CarriesAMachinesBlow`).
			return true;
		}
		AlreadyHit.Add(Target);
		LastTouchedEnemy = Target;

		// THROUGH A STAGGERED ENEMY IT FLIES ON, striking it and spending neither a pierce nor a glance: Lens of the
		// Singularity's tree (2026-12-22). Asked before the hit, which may stagger. THE BLAST WHERE IT STOPS LEAVES THIS ONE
		// OUT, as it does one struck on a glance: one shot strikes one enemy once.
		if (bPassesThroughStaggered && UCataclysmSkillEffects::IsStaggered(Target))
		{
			HitOne(Target);
			StruckOnAGlance.Add(Target);
			if (FliesOnFromOneItKilled(Target))
			{
				return false;
			}
			continue;
		}

		// ON ITS WAY BACK A SHOT THAT DOES NOT PIERCE STRIKES EVERY ENEMY IT TOUCHES AND FLIES ON TO THE HAND. Ruled by
		// the coordinating session 2026-12-12 for Thrown Axe's skill enchantment (WAR-AXE-S-1), "returns to your hand
		// after its last ricochet, hitting every enemy on the way back", and for Carom's own sentence, "then returns to
		// your hand". Until then the first enemy it touched on the way back ended its flight there, short of the hand,
		// and a return begun with ricochets unspent glanced onward again from that enemy. A piercing return (Emberhurl,
		// Spinning Axe, Wraith Knife, Hammer of Dawn) already passed through, below.
		if (bReturning && !bPierces)
		{
			HitOne(Target);
			continue;
		}

		if (!bPierces)
		{
			// IT SPLITS HERE, ON THE FIRST ENEMY IT DOES NOT PASS THROUGH, AND IT STOPS. Skirmish's skill enchantment
			// (WAR-SW-S-7, 2026-12-09): "splits on its first hit into 2-3 swords that fly on in a 40 degree spread". Before
			// a glance, as Path of Exile resolves fork before chain, so a shot a row gives ricochets splits on its first
			// contact and its swords carry the ricochets. It strikes here as it would have stopped here: the blast in
			// `Finish` strikes this enemy, or, for a shot that no longer goes off where it stops, the contact below does.
			// `Finish` then tells the firing skill, which fires the swords.
			if (SplitsInto > 0 && !bIsASplitSword)
			{
				bSplitsWhereItStops = true;
				if (!bDetonatesWhenItStops)
				{
					HitOne(Target);
					StruckWhereItStopped.Add(Target);
				}
				return true;
			}

			// AN AXE THAT GLANCES HITS THIS ONE AND TURNS, rather than stopping.
			// The Axe's Carom: "it glances from them to the next nearest and
			// onward through three more". A glance is not a pierce: a piercing
			// bolt carries straight on and never detonates, while this turns and
			// keeps its detonation for wherever it finally stops.
			if (BouncesLeft > 0)
			{
				HitOne(Target);
				--BouncesLeft;
				++BouncesMade;

				// AND IT NO LONGER GOES OFF WHERE IT STOPS. It has struck what
				// it touched, so the blast a non-piercing projectile makes would
				// hit the last enemy a second time.
				//
				// UNLESS A ROW GAVE IT ITS BOUNCES. Ruled 2026-10-07: a skill that states no bounce keeps
				// its blast for where it finally stops, and this enemy, struck here, is left out of it.
				if (bKeepsItsBlast)
				{
					StruckOnAGlance.Add(Target);
				}
				else
				{
					bDetonatesWhenItStops = false;
				}

				// "Every enemy it touches after the first adds 20% to its
				// damage." Raised after the hit, so the enemy that was struck
				// pays the old figure and the next pays the new one.
				DamagePercent += BounceDamagePercentPer;

				if (GlanceOnwardFrom(Target->GetActorLocation()))
				{
					return false;
				}

				// NOTHING LEFT TO GLANCE TO, so the throw is over. Its remaining
				// range is set to nothing rather than finishing outright, so a
				// throw that returns still comes back: Carom "glances ... onward
				// through three more ... then returns to your hand".
				RemainingRangeCm = 0.0f;
				StopReason = CataclysmProjectileStopReasons::NothingLeftToGlanceTo;
				bEndedByItsLastGlance = true;
				return false;
			}

			// AN AXE THAT HAS ALREADY GLANCED HITS BY TOUCHING, so the enemy it
			// reaches with no glances left is struck here and the throw ends.
			// Three glances touch four enemies, which is what Carom's "onward
			// through three more" means. A test caught the fourth being missed
			// when the blast was turned off and nothing replaced it.
			//
			// ITS RANGE IS SET TO NOTHING RATHER THAN FINISHING OUTRIGHT, so a
			// throw that returns still comes back to the hand.
			if (!bDetonatesWhenItStops)
			{
				HitOne(Target);
				RemainingRangeCm = 0.0f;
				StopReason = CataclysmProjectileStopReasons::StruckAnEnemy;
				bEndedByItsLastGlance = true;
				return false;
			}

			// OR IT STRIKES BY TOUCH AND FLIES ON FROM ONE IT KILLED, WHEN A ROW SAYS SO (Shard Rain, 2026-12-23). One it did
			// not kill, or one with nobody near enough, is where it stops, and its burst there leaves this one out.
			if (FliesOnAfterAKillCm > 0.0f)
			{
				HitOne(Target);
				StruckOnAGlance.Add(Target);
				return !FliesOnFromOneItKilled(Target);
			}

			// It stops here. The hit itself happens in Finish, which detonates
			// in a radius and catches this target along with anything standing
			// near it, so hitting it now as well would hit it twice.
			return true;
		}

		HitOne(Target);

		// AND ONE THAT PIERCES TURNS TO THE NEAREST FROM ONE IT KILLED, spending no pierce: both rows hold (Shard Rain with
		// "Spells pierce through all enemies in their path", ruled by the coordinating session 2026-12-23).
		if (FliesOnFromOneItKilled(Target))
		{
			return false;
		}

		// PIERCE IS HOW MANY IT PASSES THROUGH, SO IT STRIKES ONE MORE THAN THAT: the owner's ruling of 2026-12-06
		// (issue #3206), "Passes through N", the reading the instant line search in `UCataclysmProjectileSkill::Land`
		// already had. With no passes left it stops in the enemy it has just struck, and a piercing projectile does not
		// detonate there. Until #3206 it counted down before asking, so `Pierce=N` struck N.
		if (PiercesLeft <= 0)
		{
			// AND A SHOT THAT SPLITS SPLITS HERE, in the enemy its pierces ran out in: Path of Exile pierces first, then
			// forks. A piercing shot that reaches its range with pierces left stopped on no enemy and does not split.
			bSplitsWhereItStops = SplitsInto > 0 && !bIsASplitSword;
			bFinished = true;
			return false;
		}
		--PiercesLeft;
	}

	return false;
}

void ACataclysmProjectile::CarriesAMachinesBlow(ACataclysmMinion* Machine, AActor* AimedAt,
											   const FCataclysmMinionBlowFigures& Figures, float DamageFactor)
{
	bIsAMachinesBolt = true;
	MachineThatFired = Machine;
	MachineAimedAt = AimedAt;
	bMachineBoltHasATarget = AimedAt != nullptr;
	MachineOwnBlow = FMath::Max(0.0f, Figures.OwnBlow);
	MachineCritChancePercent = Figures.CritChancePercent;
	MachineCritMultiplierPercent = Figures.CritMultiplierPercent;
	MachineDamageFactor = FMath::Max(0.0f, DamageFactor);
	// NO BLAST WHERE IT STOPS: it strikes the one enemy its contact meets, and a bolt that meets none strikes nobody.
	bDetonatesWhenItStops = false;
	bPierces = false;
	PiercesLeft = 0;
}

void ACataclysmProjectile::StrikeOnly(AActor* Enemy)
{
	if (!Enemy)
	{
		return;
	}
	bStrikesOnlyOne = true;
	OnlyEnemy = Enemy;
}

bool ACataclysmProjectile::PassesOver(const AActor* Target) const
{
	return NeverStrikes.Contains(Target) || (bStrikesOnlyOne && Target != OnlyEnemy.Get());
}

void ACataclysmProjectile::TurnTowardTheOnlyEnemy(const FVector& At)
{
	AActor* Target = OnlyEnemy.Get();
	if (!bStrikesOnlyOne || bReturning || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target))
	{
		return;
	}
	const FVector Toward = (Target->GetActorLocation() - At).GetSafeNormal2D();
	if (Toward.IsNearlyZero())
	{
		return;
	}
	Direction = Toward;
	SetActorRotation(Direction.Rotation());
}

void ACataclysmProjectile::TurnTowardItsMachinesTarget(const FVector& At)
{
	AActor* Target = MachineAimedAt.Get();
	if (!bIsAMachinesBolt || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target))
	{
		return;
	}
	const FVector Toward = (Target->GetActorLocation() - At).GetSafeNormal2D();
	if (Toward.IsNearlyZero())
	{
		return;
	}
	Direction = Toward;
	SetActorRotation(Direction.Rotation());
}

void ACataclysmProjectile::StrikeAsAMachinesBolt(AActor* Target)
{
	ACataclysmMinion* Machine = MachineThatFired.Get();
	MachineStruck = Target;
	// A MACHINE GONE SINCE IT FIRED DEALS NOTHING: the blow is its, and nobody else's stats may price it.
	if (!IsValid(Machine) || Machine->IsActorBeingDestroyed() || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target))
	{
		return;
	}
	// NO ENEMY IS STRUCK BY TWO BOLTS OF ONE SHOT: recorded on contact, whatever the enemy made of the blow.
	if (LandedOnInItsUse.IsValid() && !LandedOnInItsUse->Contains(Target))
	{
		LandedOnInItsUse->Add(Target, NumberInItsUse);
	}
	++EnemiesHit;
	FCataclysmMinionBlowFigures Figures;
	Figures.OwnBlow = MachineOwnBlow;
	Figures.CritChancePercent = MachineCritChancePercent;
	Figures.CritMultiplierPercent = MachineCritMultiplierPercent;
	const TWeakObjectPtr<const ACataclysmMinion> Thrower(Machine);
	const TWeakObjectPtr<const AActor> Struck(Target);
	{
		const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(FCataclysmDeathLooks::BreaksABolt(*Machine), Target);
		Machine->DeliverBlowTo(Target, MachineDamageFactor, &Figures);
	}
	// EITHER MAY HAVE GONE WITH THE BLOW.
	if (Thrower.IsValid() && Struck.IsValid())
	{
		FCataclysmDeathLooks::ShowABoltBreak(*Thrower, *Struck, Direction);
	}
}

void ACataclysmProjectile::HitOne(AActor* Target)
{
	AActor* Firer = GetOwner();
	if (!Firer || !Target)
	{
		return;
	}
	const FCataclysmEnemyVisuals::FScopedAttack ItsAttack(*this);

	// WHATEVER THIS CONTACT ASKS OF THE FIRING SKILL, IT IS ANSWERED AS THE USE THAT FIRED THE SHOT: the burn of a use that
	// deals no damage, the strength of a stated burn by what that use cost, where it was cast from. The skill may be on
	// a later use by now (the owner's rule of 2026-12-30). Nothing while the skill still holds this shot's use.
	const FCataclysmAsAnEarlierUse AsItsOwnUse(FiringSkill.Get(), FiguresItCarries());

	// WHETHER THIS CAN BE EVADED COMES FROM SkillTags, which is carried from the
	// skill that fired it. Emberhurl is `Type.Projectile` and nothing else, so it
	// is a direct hit; a projectile whose skill is tagged `Type.AOE.PointBlank`
	// detonates and cannot be evaded. Issue #513.
	// AND ITS CRITICAL STRIKE CHANCE IS THE FIRING SKILL'S, carried the same way
	// and for the same reason: a projectile lands after the skill that fired it
	// has finished, so anything read off the character at that moment could belong
	// to a different skill. -1 means the skill states none, which is every skill
	// today and every enemy attack. Issue #657.
	FCataclysmHitDelivery Delivery;
	Delivery.CritChancePercent = CritChancePercent;

	// AND THE SHARE OF THE TARGET'S ARMOUR ITS ROW'S BLOWS IGNORE, copied when it was fired (issue #2972, slice WS4a,
	// Armor Piercing Bolt). Nought for every other shot, and for every creature's.
	Delivery.NamedArmorPenetrationPercent = ArmourIgnoredPercent;

	// AND WHAT THE FIRING SKILL COST, carried since it was fired for the same
	// reason the chance above is. A projectile lands after the skill that
	// fired it has finished, so asking the character at impact would credit
	// this blow with whatever was last paid. Issue #983.
	Delivery.SkillHealthCostPercent = SkillHealthCostPercent;

	// AND THE SKILL THAT FIRED IT, kept since it was fired. Issue #41, slice 4.
	Delivery.Skill = FiringSkill;
	Delivery.UseNumber = UseNumber; // D1-1: the blow of the use that fired it.
	// AND ITS ROW, for when that skill has gone. Issue #2764, slice 2a.
	Delivery.SkillRowWithNoSkill = FiringSkillRow;

	// AND THE ACTOR ITS USE WAS CAST FROM, which outlives the use: a skill gadget's shot landing after its one-use
	// grant has ended is still priced as the gadget's. Ruled 2026-10-16, stack 2.
	Delivery.CastBy = CastBy;

	// AND, FOR A SHOT WHOSE FIRING SKILL HAS GONE SINCE IT WAS FIRED, THE TAGS IT WAS FIRED WITH, so its hit and its kill
	// carry them as every other blow of a skill carries that skill's: a trap's rack axe landing after the trap's one-use
	// grant was removed. #2475, under #2465's ruling N1. ONLY WHEN `FiringSkill` IS STALE: a shot whose skill is still
	// there names it, and a shot fired with no skill at all, a creature's, names no tags, as before.
	Delivery.SkillTagsWithNoSkill = FiringSkill.IsStale() ? &SkillTags : nullptr;

	// AND WHERE ITS USE WAS CAST FROM, for the distance to the target. Ruled 2026-10-14: a gadget's copy.
	Delivery.bStruckFromAPoint = bStrikesFromAPoint;
	Delivery.StruckFromPoint = StrikesFromPoint;
	Delivery.StruckArea = BurstArea;

	// AND WHETHER ITS BLOWS APPLY ITS FIRER'S ON-HIT MODIFIERS: not for the Psyker's pillar shots. 2026-12-05. ABOVE
	// THE TWO SPENT FIGURES, which `TestADeployablesBlastStrikesItsWearer` reads as the last fields of this list.
	Delivery.bAppliesNoOnHitModifiers = bAppliesNoOnHitModifiers;

	// AND WHAT ITS USE SPENT FROM NEXT-USE CHARGES. Issue #1833, phase 2.
	Delivery.IncreasedDamageSpentPercent = SpentIncreasePercent;
	Delivery.DamageMultiplierSpent = SpentMoreMultiplier;

	// WHICH SIDE THE FIRER IS ON, asked before the hit for the reason
	// `UCataclysmSkillTemplate::HitTargets` gives: the hit can move what it
	// struck. The same test as any blow's, ruled 2026-09-24 for issue #1938:
	// "every enemy you strike from behind" does not leave out a thrown one.
	// FROM WHERE ITS USE WAS CAST when that was another place than the firer's, ruled 2026-10-14: a gadget's copy.
	const bool bFromBehind = bStrikesFromAPoint
		? UCataclysmSkillEffects::IsBehindFrom(StrikesFromPoint, Target)
			|| UCataclysmSkillEffects::CountsEveryHitAsFromBehind(Firer)
		: UCataclysmSkillEffects::IsBehind(Firer, Target);

	// AND EVERY LANDED CONTACT AFTER THE FIRST KEEPS THE FIRER'S LATER-HIT
	// SHARE. Issue #1686: "Projectiles deal 20%-35% less damage on each
	// subsequent hit after the first". Flat rather than per contact, ruled under
	// the owner's delegation on 2026-09-23. A `more` on this contact's whole
	// figure, so it multiplies whatever Carom's glances have already added to
	// `DamagePercent`. A firer with no stat line -- a creature -- reads 100.
	float Percent = DamagePercent;
	if (LandedContacts > 0)
	{
		const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Firer));
		const float LaterHitShare = Asking
			? Asking->StatForSkill(
				FName(UCataclysmDamageCalculation::ProjectileLaterHitDamageStat),
				SkillTags,
				UCataclysmDamageCalculation::NormalProjectileLaterHitDamage)
			: UCataclysmDamageCalculation::NormalProjectileLaterHitDamage;
		Percent *= FMath::Max(0.0f, LaterHitShare) / 100.0f;
	}

	// AND ON ITS WAY BACK, THE SHARE ITS ROWS GIVE THE RETURN: Thrown Axe's skill enchantment (WAR-AXE-S-1, ruled
	// 2026-12-12), "hitting every enemy on the way back for 50% damage". A share of the contact's whole figure, as the
	// later-hit share above is. Held at 100 at most: the sentence describes a return weaker than the throw, and two rows'
	// shares adding past the throw's own figure would make it stronger. Nought, which every shot with no such row holds,
	// is the whole figure.
	if (bReturning && ReturnDamagePercent > 0.0f)
	{
		Percent *= FMath::Min(ReturnDamagePercent, 100.0f) / 100.0f;
	}

	// AND MORE FOR EVERY ENEMY IT HAS ALREADY RUN THROUGH, when its rows give it: Skewer's skill enchantment
	// (DEM-SPR-S-1, ruled 2026-12-14), "deals 15%-25% more damage to each enemy for every enemy it has already run
	// through". Counted from the contacts this shot has landed, so an evaded contact adds nothing. The count adds rather
	// than compounds (judgement A, after Carom's per-glance figure, which adds to `DamagePercent`), multiplies with the
	// later-hit share above rather than replacing it (judgement C), and stops at `MostEnemiesPiercedCounted` (the
	// coordinating session's cap, 2026-12-14).
	if (MoreDamagePerEnemyPiercedPercent > 0.0f && LandedContacts > 0)
	{
		const int32 Counted = FMath::Min(LandedContacts, MostEnemiesPiercedCounted);
		Percent *= 1.0f + MoreDamagePerEnemyPiercedPercent * static_cast<float>(Counted) / 100.0f;
	}

	// AND THE FIRING SKILL'S OWN MORE DAMAGE FROM BEHIND, as its swing deals it (`UCataclysmSkillTemplate::HitTargets`):
	// a `more` on the contact's figure, the firing row's `MoreDamageFromBehind`, when the firer strikes it from behind
	// or the row's `RearHits` says every blow is. Ruled by the coordinating session 2026-12-12 for Gravepoint's skill
	// enchantment (DTH-DAG-H-6), "Gravepoint can be thrown ..., still dealing 40% more if it faces away". Until then a
	// thrown strike lost it: this contact asked whether it was from behind only to tell the firer's buffs. Two rows of
	// the Weapon Skills sheet state the figure, Emberpierce and Gravepoint, both Strikes, so it reaches a contact only
	// when a row throws one of them; no Projectile row states it.
	if (const UCataclysmSkillTemplate* Firing = Cast<const UCataclysmSkillTemplate>(FiringSkill.Get()))
	{
		if (Firing->Params.MoreDamageFromBehind > 0.0f && (bFromBehind || Firing->Params.bRearHits))
		{
			Percent *= 1.0f + Firing->Params.MoreDamageFromBehind / 100.0f;
		}
	}

	// AND A QUARTER OF IT INTO A CREATURE CARRYING WAR'S SHIELD WALL, "Take 75% less damage from projectiles", the
	// wording the owner accepted on 2026-11-24 (no positional weak points). HERE, WHERE EVERY PROJECTILE'S CONTACT
	// AND EVERY BLAST LANDS, and a "less" on the whole figure, so it multiplies with everything else as any "less"
	// does; one for every other target. 2026-11-25, ahead of its window.
	Percent *= UCataclysmEnemyModifiers::ShareOfProjectileDamageTaken(Target);

	// THE TARGET'S SHARE OF ITS HEALTH BEFORE THIS CONTACT, for a firing row whose stagger is gated on it, as
	// `UCataclysmSkillTemplate::HitTargets` asks it before its blow. Below nought for every other shot. Issue #3098.
	const UCataclysmSkillTemplate* MarkingSkill = Cast<const UCataclysmSkillTemplate>(FiringSkill.Get());
	const float HealthShareBeforeContact = MarkingSkill && MarkingSkill->Params.StaggerAbovePercent > 0.0f
		? UCataclysmSkillTemplate::HealthShareOf(Target)
		: -1.0f;

	// WHAT IS LAID BELOW BY THE FIRING ROW'S OWN SENTENCE, or by a running buff of the firer's, the contact does not roll.
	Delivery.AilmentsItsSkillLays = UCataclysmSkillTemplate::AilmentsABlowLays(Firer, bBurns, StatedAilment);

	FCataclysmDamageResult Resolved;
	const float Dealt = UCataclysmSkillEffects::ApplyHit(
		Firer, Target, Percent, SkillTags, Delivery, &Resolved);
	// THE FIRST LANDING OF ITS WHOLE USE, asked before the record below takes this one in. Issue #2722: mana on hit is
	// paid there and at no other contact. See `bPaidManaOnHit`.
	bool bFirstLandingOfItsUse = false;
	if (Dealt > 0.0f && !Resolved.bEvaded)
	{
		bFirstLandingOfItsUse = !bPaidManaOnHit && (!LandedOnInItsUse.IsValid() || LandedOnInItsUse->Num() == 0);
		++LandedContacts;
		// AND ONE SHOT BY ORDER IS SEEN AS ITS ORDER'S BLOW, on the first it lands on.
		if (const UCataclysmSkillTemplate* const Order = LandedContacts == 1 ? ByOrderOf.Get() : nullptr; Order && Firer)
		{
			Order->DrawAnObeyedBlow(*Firer, *Target);
		}
		if (MoreDamagePerEnemyPiercedPercent > 0.0f)
		{
			FCataclysmSkillVisuals::SetStrength(FlightLooks, static_cast<float>(LandedContacts) / MostEnemiesPiercedCounted);
		}
		// AND THE FIRST ENEMY IT LANDED ON, kept for a firing skill that orders something on it when the shot finishes
		// (Gravebell's thrown return, DTH-GS-H-2, 2026-12-14). Set once.
		if (!FirstLandedOn.IsValid() && LandedContacts == 1)
		{
			FirstLandedOn = Target;
		}

		// AND THE OTHER PROJECTILES OF ITS USE ARE TOLD, so none of them strikes this enemy. Ruled 2026-10-12. The
		// first to land keeps the enemy; a later landing of this projectile's own changes nothing.
		const TWeakObjectPtr<AActor> Landed(Target);
		if (LandedOnInItsUse.IsValid() && !LandedOnInItsUse->Contains(Landed))
		{
			LandedOnInItsUse->Add(Landed, NumberInItsUse);
		}
	}
	// AND THE OTHER CASTS OF ITS VOLLEY, when a gadget's volley fired it, for a shot that deals nothing by design as well:
	// `ApplyHit` tells them of one that deals damage. Not one that was evaded. 2026-12-21.
	if (!Resolved.bEvaded)
	{
		if (UCataclysmAbilitySystemComponent* const Using =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Firer)))
		{
			Using->NoteStruckInItsVolley(UseNumber, Target);
		}
	}
	if (Dealt > 0.0f)
	{
		++EnemiesHit;

		// A DESIGNED BURN, because `bBurns` is the firing row's own `Burn=1`.
		// Issue #917: a skill that states an ailment applies it whether or not
		// the blow hurt, and only an incidental one has to clear the damage
		// threshold.
		//
		// THE COMMENT THAT STOOD HERE SAID A BURN IS A SHARE OF THE HIT. That
		// stopped being true on 2026-08-24, when burn became a flat 25 a second.
		//
		// AN EVADED SHOT SETS NOTHING ALIGHT. Issue #1156, decided on
		// 2026-09-04: evasion says the shot never connected. One armour stopped
		// dead still burns, because armour answers whether it hurt rather than
		// whether it landed. The `Dealt > 0.0f` test above cannot ask this --
		// that figure is what was SENT and is positive for an evaded shot, which
		// is also why EnemiesHit counts one here.
		//
		// AND NOT FROM A SHOT CARRYING NO DAMAGE: the Nth attack of a worn
		// "every Nth attack" row. Issue #1833, phase 2. Its own copy, because
		// the skill's flag belongs to the next use by the time a slow shot
		// lands.
		//
		// AND, FOR A SHOT WHOSE FIRING SKILL HAS GONE, THE TAGS IT WAS FIRED WITH, as its hit carries them (#2475), so
		// a kill by the burn's ticks carries them too, with no skill name. Issue #2683, ruled 2026-11-01 (J3). Identity
		// only (J1): such a burn is priced with no skill, as it was before this.
		// NOT ON A NON-CRITICAL HIT OF A HOLDER of "Non-critical hits cannot inflict ailments", for the burn and the
		// stated ailment below alike (D2-4), and the stated chance is drawn twice for a holder of "Chance rolls on your
		// hits are made twice and the worse result kept" (D2-5). The new-code drawbacks' slice 5, 2026-12-18.
		const bool bMayInflictAilments = CataclysmChanceRolls::HitMayInflictAilments(Firer, Resolved.bWasCritical);
		if (bBurns && !Resolved.bEvaded && SpentMoreMultiplier > 0.0f && bMayInflictAilments)
		{
			UCataclysmSkillEffects::ApplyBurn(Firer, Target, Dealt,
											  /*bScalesWithInstigator=*/true,
											  /*bBurnIsDesigned=*/true,
											  /*DealtBy=*/nullptr,
											  /*Skill=*/FiringSkill.Get(),
											  /*SkillTagsWithNoSkill=*/FiringSkill.IsStale() ? &SkillTags : nullptr,
											  /*SkillRowWithNoSkill=*/FiringSkillRow);
		}

		// AND THE AILMENT THE FIRING ROW STATES, BY THE BURN'S OWN RULE: landed, and carrying damage. Issue #2580,
		// [N1]. With the firing skill when it is still there, as `UCataclysmSkillTemplate::ApplyStatedAilmentTo` lays it
		// for every blow that passes through `HitTargets`: AT THE ROW'S CHANCE AND MAGNITUDE since issue #3098 (ruled by
		// the coordinating session 2026-12-05), which until then this left out, laying it certainly and at one. AND WITH THE
		// FIRER'S OWN CHANCE ADDED (`UCataclysmAilments::LayStated`), asked with the tags it was fired with.
		if (!StatedAilment.IsEmpty() && !Resolved.bEvaded && SpentMoreMultiplier > 0.0f && bMayInflictAilments)
		{
			const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(StatedAilment);
			// A STATED BLEED STILL NEEDS HEALTH (the owner, 2026-11-26), as `ApplyStatedAilmentTo` asks.
			if (Kind && (!UCataclysmAilments::IsBleed(*Kind)
						 || UCataclysmAilments::BlowCanCarryABleed(Target, Resolved.DealtToHealth)))
			{
				FCataclysmStatedAilment Stated;
				Stated.ChancePercent = StatedAilmentChancePercent + UCataclysmSkillTemplate::EveryBlowChanceOf(Firer, *Kind);
				Stated.Magnitude = StatedAilmentMagnitude;
				Stated.SkillTags = &SkillTags;
				Stated.SkillHealthCostPercent = SkillHealthCostPercent;
				Stated.bCritical = Resolved.bWasCritical;
				Stated.Skill = FiringSkill.Get();
				Stated.SkillRowWithNoSkill = FiringSkillRow;
				UCataclysmAilments::LayStated(Firer, Target, *Kind, Stated);
			}
		}

		// AND THE WAR WEAPON SKILLS' MARKS THE FIRING ROW STATES (armour removed, damage taken increased, a stagger and an
		// execute), by the same rule, as `HitTargets` lays them after its blow. Issue #3098, ruled by the coordinating
		// session 2026-12-05: until then a flown shot laid none, so Catapult Stone's `ArmourRemoved=25` reached nothing it
		// flew into. Read off the firing skill, so a shot whose skill has gone lays none.
		if (MarkingSkill && !Resolved.bEvaded && SpentMoreMultiplier > 0.0f)
		{
			MarkingSkill->ApplyStatedHitMarksTo(Firer, Target, HealthShareBeforeContact);
		}

		// AND THE FERVOUR THIS ENEMY EARNS THE FIRER, when the shot landed.
		// Issue #1515, the Ravager's starting node: "1 for each enemy your
		// attacks hit". A projectile's contact never passes through
		// `UCataclysmSkillTemplate::HitTargets`, which pays for every other
		// skill blow, so it pays here. EACH CONTACT IS ITS OWN LANDING, as ruled
		// on 2026-09-16: a piercing shot pays for every enemy it passes through
		// and a return pass pays again. Zero for a firer without the node,
		// which is every enemy and every minion.
		if (!Resolved.bEvaded)
		{
			UCataclysmFervour::GainForEnemiesHit(
				UCataclysmTargeting::AbilitySystemOf(Firer), SkillTags,
				/*EnemiesHit=*/1);

			// AND THE FIRER'S RUNNING BUFFS ARE TOLD, BY THE SAME TEST. Issue
			// #1938: Groundbreaker's "every blow you land" and Martyr's Ember's
			// "each hit you land" name no kind of blow, and this contact never
			// passes through `HitTargets`, which tells them for every other one.
			// ONCE PER CONTACT, as the Fervour above: a piercing shot through five
			// enemies spends Martyr's Ember's store five times.
			UCataclysmSkillTemplate::NoteBlowLanded(
				Firer, Target, Target->GetActorLocation(), bFromBehind, Resolved.bWasCritical, FiringSkill.Get(), UseNumber,
				StatedAilment);

			// AND WHAT THE FIRING ROW'S BLOW CARRIES BEYOND ITS DAMAGE: the shove, the stun, the forced movement, a
			// knockdown the firer's rows carry, and the named effects. Ruled by the coordinating session 2026-11-17,
			// issue #2580. Until then a shot with a speed laid none of them -- the Spear's Skewer pinned nothing in play
			// -- because this contact never passes through `HitTargets`. THE SAME CODE, asked of the firing skill, and
			// nothing for a shot no skill fired: every creature's own shot (the Brute's rock, the Sentinel's bolt, the
			// Succubus's soulfire) is fired with none, and keeps exactly what it did. By the burn's test above: landed,
			// and carrying damage. A pin is kept for the line `OnDeath=Release` binds when the shot finishes.
			if (SpentMoreMultiplier > 0.0f)
			{
				// AND WHERE ITS BURST IS, WHEN THIS CONTACT IS PART OF ONE THAT PULLS TO IT (Dark Star, 2026-12-23).
				const TOptional<FVector> BurstsAt =
					bPullsToWhereItBursts && BurstArea.IsSet() && !BurstArea->Centres.IsEmpty()
						? TOptional<FVector>(BurstArea->Centres[0])
						: TOptional<FVector>();
				const UCataclysmSkillTemplate* Firing = Cast<const UCataclysmSkillTemplate>(FiringSkill.Get());
				// THE PULL IT CARRIES ITSELF, WHEN ITS SKILL IS GONE. See `ItsOwnPullCm`. As the skill makes it: to its middle the
				// whole way, and otherwise its own distance toward the firer.
				if (!Firing && ItsOwnPullCm.IsSet() && BurstArea.IsSet())
				{
					const FVector Toward = BurstsAt.Get(ItsOwnPullGoesTo.Get(Firer->GetActorLocation()));
					UCataclysmSkillEffects::ApplyPullFrom(Firer, Target, Toward,
														  BurstsAt.IsSet() ? 0.0f : ItsOwnPullCm.GetValue());
				}
				if (Firing)
				{
					if (Firing->LayWhatALandedShotCarries(Firer, Target, Dealt, Resolved.bWasCritical, BurstsAt))
					{
						PinnedAlongItsFlight.AddUnique(Target);
					}

					// AND WHAT THE BLOW LOOKS LIKE, by the same test: a swing shows it as it strikes, and a shot here. FROM WHERE THE SHOT
					// CAME, so that the look and the wound are on the side that was struck. `BouncesMade` counts the glances BEFORE this blow.
					Firing->DrawWhatAShotStruck(Target, Target->GetActorLocation() - Direction * 100.0, CastBy.IsValid(),
												BouncesMade + BouncesLeft > 0 ? BouncesMade : INDEX_NONE);

					// AND THE FERVOUR THE FIRING ROW PAYS FOR EACH ENEMY ITS SHOT LANDS ON, TO ITS CAP A CAST. Issue #2885,
					// the Death draft's N19, slice DS5: the Spear's Soul Lance. By the test above: landed, and carrying
					// damage. Counted against the record the use's projectiles share, or this shot's own when it was
					// handed none. Nothing for a row stating no `HitFervour`, which is every other.
					float& Stated = HitFervourStatedInItsUse.IsValid() ? *HitFervourStatedInItsUse : HitFervourStatedByThisShot;
					const float StatedBefore = Stated;
					Firing->PayHitFervourFor(Firer, Stated);
					if (Firer && Stated > StatedBefore)
					{
						// SEEN FROM EACH THAT PAID, whether the user has room for more or not.
						Firing->DrawItsOwnEffects(ECataclysmVisualMoment::PaysFervour, Target->GetActorLocation(), Firer->GetActorLocation(), Target);
					}

					// AND THE FIRING SLOT'S MANA ON HIT, TO THE FIRER, AT THE FIRST LANDING OF THE USE. Issue #2722,
					// approved by the coordinating session on 2026-11-19: "The basic attack returns 6 mana each time it
					// lands" (`docs/Cataclysm_GDD_v2.md`) names no weapon, and until then a Wand's, a Crossbow's, a
					// Staff's and a Two-Handed Crossbow's shot paid nothing, because this contact never passes through
					// `HitTargets`, which pays every other landed use. By the test above: landed, and carrying damage, as
					// `HitTargets` pays only a use whose total is above nought. A blow armour stopped dead still pays,
					// because landing is the test and not damage taken. Inert for every slot but the basic attack, whose
					// slot alone states a figure (`SkillSlots.csv`). PAID TO THE FIRER'S OWN ABILITY SYSTEM, as the
					// Fervour above is, because the shot lands after its use has ended.
					if (bFirstLandingOfItsUse)
					{
						bPaidManaOnHit = true;
						Firing->PayManaOnHitTo(UCataclysmTargeting::AbilitySystemOf(Firer));
					}
				}
			}

			// AND THE FIRER'S MINIONS REPEAT THE CONTACT, when it holds Chorus
			// and a skill fired this. Last, since a repeat carries nothing and
			// may kill the target. Issue #1515.
			UCataclysmChorus::Repeat(Firer, Target, Dealt, FiringSkill.Get());
		}
	}
}

void ACataclysmProjectile::StrikeTheWearerInItsBlast(AActor* Wearer, int32 ContactsBefore)
{
	if (!Wearer || Wearer != GetOwner())
	{
		return;
	}

	// THE DELIVERY `HitOne` BUILDS FOR AN ENEMY, FIELD FOR FIELD AND IN ITS ORDER (B3).
	// `TestADeployablesBlastStrikesItsWearer` in `tools/tests/test_generate_datatables.py` holds the two lists of fields
	// to each other.
	FCataclysmHitDelivery Delivery;
	Delivery.CritChancePercent = CritChancePercent;
	Delivery.NamedArmorPenetrationPercent = ArmourIgnoredPercent;
	Delivery.SkillHealthCostPercent = SkillHealthCostPercent;
	Delivery.Skill = FiringSkill;
	Delivery.UseNumber = UseNumber; // D1-1: the blow of the use that fired it.
	Delivery.SkillRowWithNoSkill = FiringSkillRow;
	Delivery.CastBy = CastBy;
	Delivery.SkillTagsWithNoSkill = FiringSkill.IsStale() ? &SkillTags : nullptr;
	Delivery.bStruckFromAPoint = bStrikesFromAPoint;
	Delivery.StruckFromPoint = StrikesFromPoint;
	Delivery.StruckArea = BurstArea;
	Delivery.bAppliesNoOnHitModifiers = bAppliesNoOnHitModifiers;
	Delivery.IncreasedDamageSpentPercent = SpentIncreasePercent;
	Delivery.DamageMultiplierSpent = SpentMoreMultiplier;

	// AND THE LATER-HIT SHARE AT THE COUNT THE BLAST ARRIVED WITH, as `HitOne` gives every enemy of the blast.
	float Percent = DamagePercent;
	if (ContactsBefore > 0)
	{
		const UCataclysmAbilitySystemComponent* Asking =
			Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Wearer));
		const float LaterHitShare = Asking
			? Asking->StatForSkill(FName(UCataclysmDamageCalculation::ProjectileLaterHitDamageStat), SkillTags,
								   UCataclysmDamageCalculation::NormalProjectileLaterHitDamage)
			: UCataclysmDamageCalculation::NormalProjectileLaterHitDamage;
		Percent *= FMath::Max(0.0f, LaterHitShare) / 100.0f;
	}

	// AND THEN THE SHARE'S MARK AT THE WHOLE OF THE FIGURE (B4). See `UCataclysmDeployableSelfBlast::StrikeWithASkillsBlow`.
	UCataclysmDeployableSelfBlast::StrikeWithASkillsBlow(Wearer, Percent, SkillTags, Delivery);
}

void ACataclysmProjectile::GlancesOnward(int32 InBounces, float InReachCm,
										float InDamagePercentPer, bool bInKeepsItsBlast)
{
	bKeepsItsBlast = bInKeepsItsBlast;
	BouncesLeft = FMath::Max(0, InBounces);
	BounceReachCm = FMath::Max(0.0f, InReachCm);
	BounceDamagePercentPer = InDamagePercentPer;
}

void ACataclysmProjectile::SkipsAlongTheGround(int32 Landings, float SkipCm, float SkipRadiusCm, float HopSeconds)
{
	if (Landings < 1 || SkipCm <= 0.0f || SkipRadiusCm <= 0.0f || HopSeconds <= 0.0f)
	{
		return;
	}
	SkipLandingsLeft = Landings;
	SkipEveryCm = SkipCm;
	SkipStrikeRadiusCm = SkipRadiusCm;
	SkipHopSeconds = HopSeconds;
	SkipLandingPoints.Reset();
	// ITS LANDINGS STRIKE, AND NOTHING ELSE: not its path (a lob goes over what it passes), not its own radius where it
	// ends (its last landing has struck), and no return leg (Q6). EVERY THROW SKIPS AND NONE RICOCHETS (Q2): the
	// skill's glances are taken away.
	bStrikesOnlyWhereItLands = true;
	bDetonatesWhenItStops = false;
	bWillReturn = false;
	BouncesLeft = 0;
}

bool ACataclysmProjectile::LandAndSkipOn()
{
	const FVector Here = GetActorLocation();
	SkipLandingPoints.Add(Here);
	--SkipLandingsLeft;

	// STRUCK ROUND THE LANDING, as a shot that stops strikes round where it stopped (`Finish`), with the same records:
	// an enemy one of its landings struck, or another shot of its use landed on, is not struck again (Q3, Q5).
	if (AActor* Firer = GetOwner())
	{
		const int32 LandedBefore = LandedContacts;
		bool bAnyLanded = false;
		// EACH LANDING IS A STRIKE OF AN AREA, so the Singularity's choices act on it as on a shot that stops (2026-12-22).
		const float LandsWithinCm = SkipStrikeRadiusCm * (bHalfAsWide ? UCataclysmAreaStrikes::HalfWidth : 1.0f);
		FCataclysmShotsBurst AsAnAreaSkills(*this, Firer, LandsWithinCm);
		TGuardValue<float> ItsMore(SpentMoreMultiplier, AsAnAreaSkills.MoreMultiplier());
		TGuardValue<TOptional<FCataclysmStruckArea>> Bursting(
			BurstArea, FCataclysmStruckArea(AsAnAreaSkills.BurstsAt(), LandsWithinCm));
		for (AActor* Target : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Firer, AsAnAreaSkills.BurstsAt(), LandsWithinCm))
		{
			if (StruckWhereItStopped.Contains(Target) || NeverStrikes.Contains(Target) || PassesOver(Target)
				|| WasLandedOnByAnotherOfItsUse(Target))
			{
				continue;
			}
			LandedContacts = LandedBefore;
			HitOne(Target);
			StruckWhereItStopped.Add(Target);
			bAnyLanded = bAnyLanded || LandedContacts > LandedBefore;
		}
		LandedContacts = LandedBefore + (bAnyLanded ? 1 : 0);
		// NO CIRCLE IS DRAWN WHERE IT STRUCK. One was, for 0.4 seconds; the owner, 2026-12-14: "probably doesn't need to
		// be there". A SKILL MAY HAVE A LOOK FOR IT (2026-12-24).
	}
	OnSkipLanded.Broadcast(this, SkipStrikeRadiusCm * (bHalfAsWide ? UCataclysmAreaStrikes::HalfWidth : 1.0f));

	if (SkipLandingsLeft <= 0)
	{
		StopReason = CataclysmProjectileStopReasons::EndOfRange;
		return false;
	}

	// THE NEXT HOP, ALONG THE SAME HEADING ACROSS THE GROUND. A WALL ENDS IT (Q4): the hop's path is traced along the
	// ground, lifted clear of the floor, and a blocked one is not made.
	FVector Heading = Direction;
	Heading.Z = 0.0f;
	Heading = Heading.GetSafeNormal();
	if (Heading.IsNearlyZero())
	{
		StopReason = CataclysmProjectileStopReasons::EndOfRange;
		return false;
	}
	const FVector Lift(0.0f, 0.0f, SkipWallTraceLiftCm);
	const FVector Next = Here + Heading * SkipEveryCm;
	TraceStep(Here + Lift, Next + Lift);
	if (bBlockedByGeometry)
	{
		StopReason = CataclysmProjectileStopReasons::Blocked;
		return false;
	}

	// LOBBED ON, from the ground to the ground, as `Fire` sets a lob up.
	Direction = Heading;
	TotalRangeCm = SkipEveryCm;
	RemainingRangeCm = SkipEveryCm;
	LaunchZ = Here.Z;
	LandingZ = Here.Z;
	FlightSeconds = SkipHopSeconds;
	SpeedCmPerSecond = SkipEveryCm / SkipHopSeconds;
	ApexHeightCm = LobGravityCmPerSecondSquared * SkipHopSeconds * SkipHopSeconds / 8.0f;
	return true;
}

void ACataclysmProjectile::CirclesItsThrower(float CircleCm, float Seconds, float SecondsPerTurn,
											  float StartYawDegrees)
{
	const AActor* Thrower = GetOwner();
	if (CircleCm <= 0.0f || Seconds <= 0.0f || SecondsPerTurn <= 0.0f || !Thrower)
	{
		return;
	}
	bCircles = true;
	CircleRadiusCm = CircleCm;
	CircleSecondsLeft = Seconds;
	CircleSecondsPerTurn = SecondsPerTurn;
	CircleYawDegrees = StartYawDegrees;
	CircleTurnedDegrees = 0.0f;
	CircleTurnsMade = 0;
	CircleHeightAboveThrowerCm = static_cast<float>(GetActorLocation().Z - Thrower->GetActorLocation().Z);

	// THROUGH EVERY ENEMY (Q4): a pierce count no circle can spend.
	bPierces = true;
	PiercesLeft = MAX_int32 / 2;

	// AND NO STEERING FIGURE (Q8): no glance, seek, return, split, one enemy only, or blast where it stops.
	BouncesLeft = 0;
	SeeksCursedWithinCm = 0.0f;
	bSeeksUnsplintered = false;
	FliesOnAfterAKillCm = 0.0f;
	SeeksTheCrowdWithinCm = 0.0f;
	bWillReturn = false;
	SplitsInto = 0;
	bGlancesBetweenFirstTwo = false;
	bStrikesOnlyOne = false;
	OnlyEnemy.Reset();
	bDetonatesWhenItStops = false;

	// AND ON ITS OWN ACCOUNT (Q7): not kept from an enemy another sword of its use struck.
	LandedOnInItsUse.Reset();
}

bool ACataclysmProjectile::StepRoundItsThrower(float DeltaSeconds)
{
	const AActor* Thrower = GetOwner();
	if (!IsValid(Thrower))
	{
		StopReason = CataclysmProjectileStopReasons::ThrowerGone;
		Finish();
		return false;
	}

	const float DegreesPerSecond = 360.0f / CircleSecondsPerTurn;
	const float LongestStepSeconds = CircleSecondsPerTurn / CataclysmProjectileCircleStepsPerTurn;
	float SecondsLeft = FMath::Min(DeltaSeconds, CircleSecondsLeft);
	while (SecondsLeft > 0.0f && !bFinished)
	{
		const float ThisStep = FMath::Min(SecondsLeft, LongestStepSeconds);
		SecondsLeft -= ThisStep;
		CircleSecondsLeft -= ThisStep;

		// ANTICLOCKWISE SEEN FROM ABOVE (Q2), which in this engine's left-handed frame is the yaw growing smaller: a yaw
		// that grows turns from X toward Y, and Y is to the right of X seen from above.
		const float Turned = DegreesPerSecond * ThisStep;
		CircleYawDegrees -= Turned;
		CircleTurnedDegrees += Turned;

		// A WHOLE TURN, AND EVERY ENEMY MAY BE STRUCK AGAIN (Q1).
		if (CircleTurnedDegrees >= 360.0f)
		{
			CircleTurnedDegrees -= 360.0f;
			++CircleTurnsMade;
			AlreadyHit.Reset();
		}

		const FVector Previous = GetActorLocation();
		const FVector Centre = Thrower->GetActorLocation();
		FVector At = Centre + FRotator(0.0f, CircleYawDegrees, 0.0f).Vector() * CircleRadiusCm;
		At.Z = Centre.Z + CircleHeightAboveThrowerCm;

		// FACING ALONG ITS TURN, a quarter turn behind where it stands on the circle, so a drawn sword points the way it
		// travels.
		Direction = FRotator(0.0f, CircleYawDegrees - 90.0f, 0.0f).Vector();
		SetActorRotation(Direction.Rotation());

		// NOT TRACED AGAINST THE WORLD (Q3): walls do not stop it. Its first piece runs from the hand that threw it to
		// its place on the circle, and strikes what stands on that line, as a throw does.
		SetActorLocation(At);
		// EVERY TURN IS NOTED, AND NO GROUND IS EVER LAID ALONG THEM. Issue #3250. The one skill a row makes circle,
		// Skirmish, states no ground, so `UCataclysmProjectileSkill::LeaveGroundForFlight` returns at its
		// `if (!Params.LeavesGround())` before it reads the path; and a minion on the path is set off once, however many
		// turns pass it (`DetonateOwnMinionsWhere` asks of each minion, not of each turn).
		// `tools/tests/test_a_circling_throw_leaves_no_ground.py` fails when a row makes a skill that states ground circle:
		// eight turns of it would leave about 64 patches.
		NoteStep(Previous, At);
		if (!bOnlySeen)
		{
			HitAlongStep(Previous, At);
		}
	}

	if (!bFinished && CircleSecondsLeft <= 0.0f)
	{
		StopReason = CataclysmProjectileStopReasons::CircledItsTime;
		Finish();
	}
	return !bFinished;
}

void ACataclysmProjectile::JoinsAUse(
	const TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>>& InLandedOnInItsUse, int32 InNumberInItsUse)
{
	LandedOnInItsUse = InLandedOnInItsUse;
	NumberInItsUse = InNumberInItsUse;
}

bool ACataclysmProjectile::WasLandedOnByAnotherOfItsUse(AActor* Target) const
{
	// ANOTHER CAST OF ITS VOLLEY FIRST, because a shot fired alone holds no record of its own use. 2026-12-21.
	const UCataclysmAbilitySystemComponent* const Using = UseNumber > 0 && Target
		? Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(GetOwner()))
		: nullptr;
	if (Using && !Using->MayStrikeInItsVolley(UseNumber, Target))
	{
		return true;
	}
	if (!LandedOnInItsUse.IsValid() || !Target)
	{
		// Fired alone, which is every projectile of a user with no row and every creature's.
		return false;
	}
	// AND NEVER FOR A USE THAT SHOTGUNS (`bShotguns`): it strikes as though fired alone, and keeps the record only for
	// which landing pays mana.
	if (bShotguns)
	{
		return false;
	}
	const int32* LandedBy = LandedOnInItsUse->Find(TWeakObjectPtr<AActor>(Target));
	return LandedBy && *LandedBy != NumberInItsUse;
}

void ACataclysmProjectile::TurnTowardAPull(const FVector& At, float Seconds)
{
	// A LOBBED SHOT IS NOT TURNED: it is aimed at a point and must land there. Infernal Rain's fireball makes its patch
	// where it was aimed, and a Brute's rock lands on its marker; bent by a well, either would land somewhere else.
	// Ruled by the coordinating session, 2026-10-01.
	if (FlightSeconds > 0.0f)
	{
		return;
	}

	// THE REGISTER, NOT THE WORLD: three zones at most are read, whatever else is on the floor.
	const UWorld* World = GetWorld();
	const ACataclysmGroundZone* Nearest = nullptr;
	float NearestCm = 0.0f;
	for (const TWeakObjectPtr<ACataclysmGroundZone>& One : ACataclysmGroundZone::ProjectilePullZones())
	{
		const ACataclysmGroundZone* Zone = One.Get();
		if (!IsValid(Zone) || Zone->GetWorld() != World || !Zone->Covers(At))
		{
			continue;
		}
		const float Cm = FVector::Dist2D(At, Zone->GetActorLocation());
		if (!Nearest || Cm < NearestCm)
		{
			Nearest = Zone;
			NearestCm = Cm;
		}
	}
	if (!Nearest || NearestCm <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	// ON THE GROUND PLANE, AS THE FLIGHT IS: the heading turns toward the centre by at most the zone's figure.
	const FVector Toward = (Nearest->GetActorLocation() - At).GetSafeNormal2D();
	const float Heading = FMath::Atan2(Direction.Y, Direction.X);
	const float Wanted = FMath::Atan2(Toward.Y, Toward.X);
	const float Most = FMath::DegreesToRadians(Nearest->ProjectilePullDegreesPerSecond()) * Seconds;
	const float Turned = Heading + FMath::Clamp(FMath::FindDeltaAngleRadians(Heading, Wanted), -Most, Most);
	Direction = FVector(FMath::Cos(Turned), FMath::Sin(Turned), 0.0f);
	// AND THE ACTOR TURNS WITH ITS HEADING, as it does on a glance and a return, so a thrown weapon it draws still
	// points along its flight.
	SetActorRotation(Direction.Rotation());
}

const TCHAR* ACataclysmProjectile::SeeksTheCrowdMetresStat = TEXT("projectiles_seek_the_crowd_metres");

bool ACataclysmProjectile::StillSeeks() const
{
	if (bSeeksUnsplintered)
	{
		return FlightSeconds <= 0.0f && !bReturning && !bIsASplitSword;
	}
	const bool bByLens = SeeksTheCrowdWithinCm > 0.0f && !bStrikesOnlyOne && !bIsAMachinesBolt;
	return (SeeksCursedWithinCm > 0.0f || bByLens) && FlightSeconds <= 0.0f && !bReturning && !bIsASplitSword && BouncesMade == 0
		&& AlreadyHit.IsEmpty();
}

bool ACataclysmProjectile::IsAheadAndStrikeable(AActor* Enemy, const FVector& At, float ReachCm) const
{
	// ALIVE AND HOSTILE TO ITS FIRER, and not one a hit would pass over (C3, ruled 2026-12-09), or it would turn toward an
	// enemy it then flies through.
	if (!UCataclysmTargeting::IsHostileTo(Enemy, GetOwner()) || AlreadyHit.Contains(Enemy) || NeverStrikes.Contains(Enemy)
		|| WasLandedOnByAnotherOfItsUse(Enemy))
	{
		return false;
	}
	// IN REACH AND AHEAD, on the ground plane as the flight is. An enemy at its very centre is one this step strikes.
	const FVector Flat = (Enemy->GetActorLocation() - At) * FVector(1.0, 1.0, 0.0);
	if (Flat.IsNearlyZero() || Flat.SizeSquared() > FMath::Square(ReachCm))
	{
		return false;
	}
	return FVector::DotProduct(Direction, Flat.GetSafeNormal())
		>= FMath::Cos(FMath::DegreesToRadians(SeekAheadDegrees)) - KINDA_SMALL_NUMBER;
}

bool ACataclysmProjectile::IsUnsplintered(const AActor* Enemy)
{
	// ASKED AS THE CONDITION `target_carries_void_splinter` ASKS IT.
	const FGameplayTag Splinter = UCataclysmDebuffs::VoidSplinterTag();
	return !Splinter.IsValid() || !UCataclysmDebuffs::TagsOnActor(Enemy).HasTag(Splinter);
}

bool ACataclysmProjectile::FliesOnFromOneItKilled(const AActor* Target)
{
	if (FliesOnAfterAKillCm <= 0.0f || bReturning || !UCataclysmSkillEffects::IsDead(Target))
	{
		return false;
	}
	TGuardValue<float> Reach(BounceReachCm, FliesOnAfterAKillCm);
	return GlanceOnwardFrom(Target->GetActorLocation());
}

AActor* ACataclysmProjectile::NearestUnsplinteredAhead(const FVector& At) const
{
	if (RemainingRangeCm > 0.0f)
	{
		for (AActor* Candidate : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), GetOwner(), At, RemainingRangeCm))
		{
			if (IsUnsplintered(Candidate) && IsAheadAndStrikeable(Candidate, At, RemainingRangeCm))
			{
				return Candidate;
			}
		}
	}
	return nullptr;
}

AActor* ACataclysmProjectile::LookForOneToSeek(const FVector& At) const
{
	// THE SKILL'S OWN SEEK FIRST, FOR A SHOT THAT HAS ONE. With nobody unsplintered ahead it turns as any other shot of its
	// user's does (ruled by the coordinating session 2026-12-23), and like those only until it has struck.
	if (bSeeksUnsplintered)
	{
		AActor* Clean = NearestUnsplinteredAhead(At);
		if (Clean || !AlreadyHit.IsEmpty() || BouncesMade > 0)
		{
			return Clean;
		}
	}

	// NO FURTHER THAN IT CAN STILL FLY, ruled 2026-12-09, judgement (b): it never turns toward an enemy it cannot reach.
	// `FindEnemiesInSphere` answers nearest first.
	if (const float CursedCm = FMath::Min(SeeksCursedWithinCm, RemainingRangeCm); CursedCm > 0.0f)
	{
		for (AActor* Candidate : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), GetOwner(), At, CursedCm))
		{
			if (UCataclysmSkillEffects::CarriesACurse(Candidate) && IsAheadAndStrikeable(Candidate, At, CursedCm))
			{
				return Candidate;
			}
		}
	}

	AActor* Crowded = nullptr;
	int32 Most = -1;
	const float LensCm = FMath::Min(SeeksTheCrowdWithinCm, RemainingRangeCm);
	if (LensCm > 0.0f && !bStrikesOnlyOne && !bIsAMachinesBolt)
	{
		for (AActor* Candidate : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), GetOwner(), At, LensCm))
		{
			if (!IsAheadAndStrikeable(Candidate, At, LensCm))
			{
				continue;
			}
			const int32 Others = UCataclysmNeighbours::RealCount(GetOwner(), Candidate);
			if (Others > Most)
			{
				Most = Others;
				Crowded = Candidate;
			}
		}
	}
	return Crowded;
}

bool ACataclysmProjectile::StillWorthSeeking(AActor* Enemy, const FVector& At) const
{
	if (bSeeksUnsplintered)
	{
		if (IsUnsplintered(Enemy))
		{
			return IsAheadAndStrikeable(Enemy, At, RemainingRangeCm);
		}
		// A SPLINTERED ONE ONLY WHILE NOBODY UNSPLINTERED IS AHEAD, and only until it has struck.
		if (!AlreadyHit.IsEmpty() || BouncesMade > 0 || NearestUnsplinteredAhead(At))
		{
			return false;
		}
	}
	return (UCataclysmSkillEffects::CarriesACurse(Enemy)
			&& IsAheadAndStrikeable(Enemy, At, FMath::Min(SeeksCursedWithinCm, RemainingRangeCm)))
		|| IsAheadAndStrikeable(Enemy, At, FMath::Min(SeeksTheCrowdWithinCm, RemainingRangeCm));
}

void ACataclysmProjectile::TurnTowardWhatItSeeks(const FVector& At, float Seconds)
{
	if (!StillSeeks())
	{
		Sought.Reset();
		return;
	}

	// THE ENEMY IT HAS, while it is still one it would pick.
	AActor* Enemy = Sought.Get();
	if (Enemy && !StillWorthSeeking(Enemy, At))
	{
		Sought.Reset();
		Enemy = nullptr;
	}

	// OR THE ONE IT WOULD PICK, looked for at most every `SeekSearchEverySeconds`.
	SecondsSinceSeekSearch += Seconds;
	if (!Enemy && SecondsSinceSeekSearch >= SeekSearchEverySeconds - KINDA_SMALL_NUMBER)
	{
		SecondsSinceSeekSearch = 0.0f;
		Enemy = LookForOneToSeek(At);
		Sought = Enemy;
	}
	if (!Enemy)
	{
		return;
	}

	// ON THE GROUND PLANE, BY AT MOST ITS FIGURE, as `TurnTowardAPull` turns toward a well.
	const FVector Toward = (Enemy->GetActorLocation() - At).GetSafeNormal2D();
	const float Heading = FMath::Atan2(Direction.Y, Direction.X);
	const float Wanted = FMath::Atan2(Toward.Y, Toward.X);
	const float Most = FMath::DegreesToRadians(SeekTurnDegreesPerSecond) * Seconds;
	const float Turned = Heading + FMath::Clamp(FMath::FindDeltaAngleRadians(Heading, Wanted), -Most, Most);
	Direction = FVector(FMath::Cos(Turned), FMath::Sin(Turned), 0.0f);
	SetActorRotation(Direction.Rotation());
}

bool ACataclysmProjectile::TakenByAVoidAura(const FVector& From, const FVector& To)
{
	// ROLLED ONCE AND NEVER AGAIN, and only for a shot that deals something: a shot that only shows has nothing to
	// consume. Ruled 2026-10-17 (O9).
	if (bVoidAuraRolled || DamagePercent <= 0.0f)
	{
		return false;
	}
	const UCataclysmAbilitySystemComponent* Wearer =
		UCataclysmVoidAura::AuraThatReaches(GetOwner(), GetWorld(), From, To);
	if (!Wearer)
	{
		return false;
	}
	bVoidAuraRolled = true;
	if (!UCataclysmVoidAura::RollConsumes(UCataclysmVoidAura::ConsumeChanceOf(Wearer)))
	{
		return false;
	}

	// CONSUMED: IT ENDS HERE WITH NO BLAST, NO HIT AND NO AILMENT. A lobbed blast is taken in the air, before it
	// lands, which is why O9 chose the flight over the hit. `OnFinished` is still broadcast, so whatever counts the
	// firer's shots in the air still hears that this one has stopped.
	bConsumedByAVoidAura = true;
	bDetonatesWhenItStops = false;
	UCataclysmCombatOverlay::RecordProjectileConsumed(this, GetActorLocation());
	StopReason = CataclysmProjectileStopReasons::ConsumedByAVoidAura;
	Finish();
	return true;
}

bool ACataclysmProjectile::GlanceOnwardFrom(const FVector& At)
{
	AActor* Firer = GetOwner();
	if (!Firer || BounceReachCm <= 0.0f)
	{
		return false;
	}

	// BETWEEN THE FIRST TWO IT STRUCK, when a row says so, once there are two. Carom's skill enchantment, DEM-AXE-H-3,
	// 2026-12-12. Until the second is struck it glances as it always did, so the second is found the usual way.
	if (bGlancesBetweenFirstTwo)
	{
		if (GlancePair.Num() < 2 && LastTouchedEnemy.IsValid() && !GlancePair.Contains(LastTouchedEnemy))
		{
			GlancePair.Add(LastTouchedEnemy);
		}
		if (GlancePair.Num() == 2)
		{
			return GlanceToTheOtherOfTheTwo(At);
		}
	}

	// NEAREST TO WHERE IT JUST LANDED, not to the caster. "It glances from them
	// to the next nearest" describes a chain travelling outward through a group,
	// which is what makes Carom worth throwing into a crowd.
	for (AActor* Candidate : UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Firer, At, BounceReachCm))
	{
		if (AlreadyHit.Contains(Candidate) || NeverStrikes.Contains(Candidate))
		{
			continue;
		}

		// NOR TOWARD ONE ANOTHER PROJECTILE OF ITS USE HAS LANDED ON, which it could not strike. Ruled 2026-10-12.
		if (WasLandedOnByAnotherOfItsUse(Candidate))
		{
			continue;
		}

		// THE SAME THREE THINGS `BeginReturn` SETS, for the same reason: a
		// direction to travel, how far is left, and which way to face.
		const FVector Toward = Candidate->GetActorLocation() - At;
		const FVector Flat = FVector(Toward.X, Toward.Y, 0.0f);
		if (Flat.IsNearlyZero())
		{
			continue;
		}

		Direction = Flat.GetSafeNormal();
		RemainingRangeCm = Flat.Size();
		SetActorRotation(Direction.Rotation());
		return true;
	}

	return false;
}

bool ACataclysmProjectile::GlanceToTheOtherOfTheTwo(const FVector& At)
{
	AActor* Other = (GlancePair[0] == LastTouchedEnemy ? GlancePair[1] : GlancePair[0]).Get();

	// NEVER A NEW ONE: an Other that is gone, dead, beyond glance reach or landed on by another projectile of its use
	// ends the glances, ruled 2026-12-12, because the sentence says "instead of seeking new ones".
	if (!IsValid(Other) || UCataclysmSkillEffects::IsDead(Other)
		|| !UCataclysmTargeting::IsHostileTo(Other, GetOwner()) || WasLandedOnByAnotherOfItsUse(Other))
	{
		return false;
	}
	const FVector Toward = Other->GetActorLocation() - At;
	const FVector Flat = FVector(Toward.X, Toward.Y, 0.0f);
	if (Flat.IsNearlyZero() || Flat.SizeSquared() > FMath::Square(BounceReachCm))
	{
		return false;
	}

	// STRUCK AGAIN, so it is taken out of what this flight has hit; and the only enemy it strikes on the way, so it
	// passes over every other one and turns toward this one if it moves.
	AlreadyHit.Remove(Other);
	StrikeOnly(Other);
	Direction = Flat.GetSafeNormal();
	RemainingRangeCm = Flat.Size();
	SetActorRotation(Direction.Rotation());
	return true;
}

void ACataclysmProjectile::BeginReturn()
{
	bReturning = true;

	// AND ON ITS WAY BACK IT STRIKES AS ANY RETURN DOES, not only the one enemy a glance between two last gave it
	// (DEM-AXE-H-3, 2026-12-12): the return is unchanged.
	bStrikesOnlyOne = false;
	OnlyEnemy.Reset();

	// CLEARED, because Emberhurl "hits once going out and once returning to your
	// hand". Everything it passed on the way out is a legal target again on the
	// way back.
	AlreadyHit.Reset();

	// BUT NOT THE ENEMY IT TURNED AT, when its last glance ended the flight: it is struck by the blow that ended the
	// throw, and the shot turns inside its body, so without this the first sub-step home struck it again with no
	// travel between. Thrown Axe's "returns to your hand after its last ricochet, hitting every enemy on the way
	// back" (WAR-AXE-S-1) is the enemies passed on the way back. A return that ran out of range (Emberhurl) turns
	// where nobody was struck, so every enemy it passed going out is a target again, as above. 2026-12-12.
	if (bEndedByItsLastGlance && LastTouchedEnemy.IsValid())
	{
		AlreadyHit.Add(LastTouchedEnemy);
	}

	// AND IT DOES NOT GO OFF IN THE HAND. A shot that does not pierce and has not glanced still holds the blast it would
	// make where it stopped; a return stops at the thrower, so that blast would strike whatever stood round the
	// thrower's feet. Of the Weapon Skills rows, Carom is the one returning shot that does not pierce, and before
	// 2026-12-12 no enchantment row gave a return. Ruled with the steering below, 2026-12-12.
	bDetonatesWhenItStops = false;

	// TOWARD THE HAND, NOT BACK ALONG ITS LAST HEADING. Ruled by the coordinating session 2026-12-12, for Thrown Axe's
	// skill enchantment (WAR-AXE-S-1) and for Carom's own sentence, "then returns to your hand". Until then this
	// reversed the heading and flew the distance back to where it was thrown from, which after a glance is the reverse
	// of the glance: Carom came back several metres to the side of the thrower. `TurnTowardWhereItReturns` sets the
	// heading and the range, and `Step` asks it again every sub-step, so the shot follows a thrower who moves.
	TurnTowardWhereItReturns(GetActorLocation());
	OnTurnedBack.Broadcast(this);
}

FVector ACataclysmProjectile::WhereItReturnsTo() const
{
	// A USE CAST FROM ANOTHER PLACE COMES BACK TO THAT PLACE, which is where it was thrown from: a gadget's copy of the
	// player's skill (ruled 2026-10-14, `bStrikesFromAPoint`). So does a shot whose thrower is gone.
	const AActor* Firer = GetOwner();
	if (bStrikesFromAPoint || !IsValid(Firer))
	{
		return StartedAt;
	}
	return Firer->GetActorLocation();
}

void ACataclysmProjectile::TurnTowardWhereItReturns(const FVector& At)
{
	if (!bReturning)
	{
		return;
	}

	// ACROSS THE GROUND, as every range is (see `Step`). The range left is the distance to the hand now, so the flight
	// ends when it gets there however far the thrower has walked.
	const FVector Toward = WhereItReturnsTo() - At;
	const FVector Flat(Toward.X, Toward.Y, 0.0f);
	RemainingRangeCm = Flat.Size();
	if (Flat.IsNearlyZero())
	{
		return;
	}
	Direction = Flat.GetSafeNormal();
	SetActorRotation(Direction.Rotation());
}

void ACataclysmProjectile::KeepWarningUntilItLands(ACataclysmTelegraphMarker* Marker)
{
	if (HeldLandingWarning.Get() != Marker)
	{
		DismissLandingWarning();
	}
	HeldLandingWarning = Marker;
}

void ACataclysmProjectile::DismissLandingWarning()
{
	if (ACataclysmTelegraphMarker* Marker = HeldLandingWarning.Get())
	{
		Marker->Dismiss();
	}
	HeldLandingWarning = nullptr;
}

void ACataclysmProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A SHOT REMOVED BEFORE IT LANDED -- a floor change, a void aura -- warns of nothing any longer.
	DismissLandingWarning();
	// AND WHAT SHOWED IT HANG goes with it.
	FCataclysmSkillVisuals::EndLasting(HangLooks);
	// NOR DOES IT KEEP A HAND EMPTY, however it went: a hand is never empty for longer than what it threw is there.
	FCataclysmEmptyHand::NoLonger(*this);
	// AND A SHOT REMOVED WHILE IT CARRIED ITS FIRER SETS IT DOWN, so the firer does not go on passing through bodies
	// (DEM-GAX-S-1, 2026-12-14). See `CarryItsFirer`.
	SetDownWhatItCarries();
	// AND WHOEVER WAITS FOR IT IS TOLD IT WILL NOT COME DOWN. Not as the world itself goes. See `OnRemoved`.
	if (!bFinishedAndSettled && EndPlayReason == EEndPlayReason::Destroyed)
	{
		OnRemoved.Broadcast(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ACataclysmProjectile::StopWhereItIs(const TCHAR* Why)
{
	if (bFinished)
	{
		return;
	}
	StopReason = Why;
	HangsForSeconds = 0.0f;
	Finish();
}

void ACataclysmProjectile::EndCaughtByCoils()
{
	if (bFinished)
	{
		return;
	}
	// CAUGHT: IT ENDS HERE AND DELIVERS NOTHING, as a void aura's consumed shot does. Coil of Embers' skill enchantment,
	// DEM-WHP-P-6, 2026-12-18. Nothing it would do where it stops is done: no blast, no end burst, no splinters, no
	// bounce on from a break, and it does not come back. No split either.
	bCaughtByCoils = true;
	bDetonatesWhenItStops = false;
	EndBurstRadiusCm = 0.0f;
	SplintersAtEndInto = 0;
	BreakBounces = 0;
	bWillReturn = false;
	bSplitsWhereItStops = false;
	StopReason = CataclysmProjectileStopReasons::CaughtByCoils;
	Finish();
}

void ACataclysmProjectile::EndRecalledToTheHand()
{
	if (bFinished)
	{
		return;
	}
	// TAKEN BACK INTO THE HAND: IT ENDS HERE AND DELIVERS NOTHING MORE, as a caught shot does (Sundering Arc's skill
	// enchantment, WAR-GAX-H-1, 2026-12-19). The arc that recalled it is the blow.
	bDetonatesWhenItStops = false;
	EndBurstRadiusCm = 0.0f;
	SplintersAtEndInto = 0;
	BreakBounces = 0;
	bWillReturn = false;
	bSplitsWhereItStops = false;
	StopReason = CataclysmProjectileStopReasons::RecalledToTheHand;
	Finish();
}

void ACataclysmProjectile::CarryItsFirer(AActor* Firer)
{
	if (!Firer || bFinished)
	{
		return;
	}
	// "AND IT DOES NOT COME BACK": it ends where it would have turned.
	bWillReturn = false;
	Carried = Firer;
	CarriedFrom = Firer->GetActorLocation();
	// "THROUGH THE LINE": through enemy bodies for the whole carry.
	if (ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Firer))
	{
		Base->SetMovesThroughHostiles(true);
	}
	UE_LOG(LogCataclysm, Log, TEXT("A shot of %s's carries it."), *GetNameSafe(Firer));
}

void ACataclysmProjectile::CarryBy(const FVector& Delta)
{
	AActor* Firer = Carried.Get();
	FVector Flat = Delta;
	Flat.Z = 0.0f;
	if (Firer && !Flat.IsNearlyZero())
	{
		UCataclysmMovement::MoveWithoutSticking(Firer, Flat);
	}
}

bool ACataclysmProjectile::HasComeBack() const
{
	return bFinished
		&& (StopReason == CataclysmProjectileStopReasons::CameBack || StopReason == CataclysmProjectileStopReasons::RecalledToTheHand);
}

void ACataclysmProjectile::SetDownWhatItCarries()
{
	AActor* Firer = Carried.Get();
	Carried.Reset();
	FCataclysmSkillVisuals::EndLasting(CarriedLooks);
	if (!Firer)
	{
		return;
	}
	if (ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Firer))
	{
		Base->SetMovesThroughHostiles(false);
	}
	UCataclysmMovement::StepOutOfEnemies(Firer, CarriedFrom);
	UE_LOG(LogCataclysm, Log, TEXT("A shot set %s down %.0fcm from where it was thrown."), *GetNameSafe(Firer),
		   FVector::Dist2D(CarriedFrom, Firer->GetActorLocation()));
}

bool ACataclysmProjectile::BeginsToHang()
{
	if (HangsForSeconds <= 0.0f || bPierces || !bDetonatesWhenItStops || bOnlySeen || !GetOwner())
	{
		return false;
	}
	HangSecondsLeft = HangsForSeconds;
	HangsForSeconds = 0.0f;
	// THE GROUND UNDER IT DRAWS, for as long as it hangs. UNSEEN: what is seen is the star.
	ACataclysmGroundZone::SpawnPull(GetOwner(), GetActorLocation(), HangDrawsWithinCm, HangSecondsLeft, HangDrawsCmPerSecond,
									/*bSeen=*/false);
	if (ShowsItHanging)
	{
		HangLooks = ShowsItHanging(*this);
		bWasSeenHanging = true;
	}
	return true;
}

void ACataclysmProjectile::Finish()
{
	if (bFinishedAndSettled)
	{
		return;
	}
	// IT HANGS FIRST, WHEN IT IS TOLD TO. NOT FINISHED YET, so its steps go on.
	if (BeginsToHang())
	{
		bFinished = false;
		return;
	}
	FCataclysmSkillVisuals::EndLasting(HangLooks);
	bFinishedAndSettled = true;
	bFinished = true;
	SetActorTickEnabled(false);
	// THE HAND THAT THREW IT IS FULL AGAIN: it is caught, or it has landed and is gone (`FCataclysmEmptyHand`).
	FCataclysmEmptyHand::NoLonger(*this);
	// A CARRY ENDS WHERE THE SHOT DOES, however it ends (DEM-GAX-S-1, 2026-12-14). See `CarryItsFirer`.
	SetDownWhatItCarries();
	// A SHOT THAT IS ONLY SEEN STRIKES NOTHING WHERE IT STOPS, and splits into nothing: the attack it showed has struck
	// (`FallOnto`). It is seen landing and lingers as any shot does.
	if (bOnlySeen)
	{
		OnFinished.Broadcast(this);
		SetLifeSpan(CataclysmProjectileLingerSeconds);
		return;
	}
	// A WALL A SKILL RAISED MAY KEEP WHAT STOPPED IN IT IN SIGHT. By the reason and not by `bBlockedByGeometry`, which may be left from earlier in
	// the flight.
	if (StopReason == CataclysmProjectileStopReasons::Blocked)
	{
		if (ACataclysmTerrain* const Wall = Cast<ACataclysmTerrain>(BlockedBy.Get()))
		{
			Wall->LetItStick(GetActorLocation(), GetActorLocation() - Direction * 100.0f);
		}
	}

	// A PROJECTILE THAT DOES NOT PIERCE DETONATES WHERE IT STOPPED, and where it
	// stopped is now a real place rather than where it was aimed. Blood Pyre and
	// Magma Quake go off against the first thing they touch, against the wall
	// that blocked them, or at the end of the throw if they touch nothing.
	if (!bPierces && bDetonatesWhenItStops)
	{
		if (AActor* Firer = GetOwner())
		{
			// ONE DETONATION IS ONE LANDING, however many it catches. Issue #1686,
			// ruled under the owner's delegation on 2026-09-23. Every enemy in
			// the blast is struck at the count the projectile arrived with, and
			// the count moves by one afterwards if any of them was landed on.
			const int32 LandedBefore = LandedContacts;
			bool bAnyLanded = false;
			// THE SINGULARITY'S CHOICES FIRST: whom they pull to where it bursts, where that then is, and at how much of its
			// damage. Everybody else's shot bursts where it stopped.
			FCataclysmShotsBurst AsAnAreaSkills(*this, Firer, RadiusCm);
			const FVector BurstsAt = AsAnAreaSkills.BurstsAt();
			TGuardValue<float> ItsMore(SpentMoreMultiplier, AsAnAreaSkills.MoreMultiplier());
			TGuardValue<TOptional<FCataclysmStruckArea>> Bursting(
				BurstArea, FCataclysmStruckArea(BurstsAt, RadiusCm));
			for (AActor* Target : UCataclysmTargeting::FindEnemiesInSphere(
					GetWorld(), Firer, BurstsAt, RadiusCm))
			{
				// NOT ONE IT ALREADY STRUCK BY GLANCING FROM THEM. Ruled 2026-10-07. Empty unless a row gave
				// the shot its bounces.
				if (StruckOnAGlance.Contains(Target) || PassesOver(Target))
				{
					continue;
				}

				// NOR ONE ANOTHER PROJECTILE OF ITS USE HAS LANDED ON. Ruled 2026-10-12. Asked for each enemy in
				// turn, so one this blast itself lands on is not then refused to it.
				if (WasLandedOnByAnotherOfItsUse(Target))
				{
					continue;
				}
				LandedContacts = LandedBefore;
				HitOne(Target);
				StruckWhereItStopped.Add(Target);
				if (LandedContacts > LandedBefore && !bAnyLanded)
				{
					// THE SEARCH NAMES THE NEAREST FIRST.
					bAnyLanded = true;
					NearestItsBurstLandedOn = Target;
				}
			}

			// AND THE FIRER ITSELF, WHEN ITS DEPLOYABLE CAST THE USE AND IT STANDS INSIDE THE BLAST. Ruled 2026-10-19 (B2,
			// B5), for "Your deployables and traps deal full damage to you if you are within their blast radius". THE
			// DEPLOYABLE IS THE ONE THE SHOT CARRIES, `CastBy`, so a shot landing after its use has ended still knows it.
			// The wearer is no landing: the count below is the enemies'. AND A SKILL TRAP ALREADY USED UP IS FOUND BY
			// THE IDENTITY THE SHOT CARRIES (traps layer 7, K1, ruled 2026-10-22), since every shot of a trap's cast
			// lands after the trap is gone and `Get` then answers null.
			if (AActor* Wearer = UCataclysmDeployableSelfBlast::WearerInSphere(
					GetWorld(), Firer, CastBy.Get(), GetActorLocation(), RadiusCm, CastBy))
			{
				StrikeTheWearerInItsBlast(Wearer, LandedBefore);
			}
			LandedContacts = LandedBefore + (bAnyLanded ? 1 : 0);
			// WHERE THE FIRING SKILL DRAWS IT (`UCataclysmProjectileSkill::DrawWhereAShotBurst`).
			BurstAt = BurstsAt;
			bItsBurstLanded = bAnyLanded;

			// AND IT BOUNCES ON TO THE NEAREST ENEMY NO VIAL OF ITS THROW HAS BROKEN ON, WHEN A ROW SAYS SO (DTH-FST-S-2,
			// 2026-12-14). See `BreakBounces`. Only chosen here; the firing skill flies it (`OnSplit` below).
			if (BreakBounces > 0 && BreakBounceCm > 0.0f)
			{
				for (AActor* Near :
					 UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Firer, GetActorLocation(), BreakBounceCm))
				{
					if (!StruckWhereItStopped.Contains(Near) && !AlreadyHit.Contains(Near) && !NeverStrikes.Contains(Near)
						&& !UCataclysmSkillEffects::IsDead(Near))
					{
						bBouncesOnWhereItBroke = true;
						BounceTo = FVector(Near->GetActorLocation().X, Near->GetActorLocation().Y, GetActorLocation().Z);
						UE_LOG(LogCataclysm, Log, TEXT("%s's shot broke and bounces on to %s, %d bounce(s) left after it."),
							   *GetNameSafe(Firer), *GetNameSafe(Near), BreakBounces - 1);
						break;
					}
				}
			}
		}
	}

	// A PIERCING SHOT A ROW GAVE AN END BURST STRIKES EVERY ENEMY WITHIN IT WHERE IT STOPPED, at the row's share of its
	// damage. "Your Siege Bolt bursts where its flight ends, dealing 50% of its damage in 3 metres". NOT AN ENEMY IT
	// ALREADY STRUCK ON ITS WAY, NOR ONE ANOTHER SHOT OF ITS USE LANDED ON, unless its use shotguns: the owner, 2026-12-05,
	// "anything that sends multiple projectiles/explosions/fissures/etc can only hit the same target once". NOT FOR A SHOT
	// A VOID AURA CONSUMED, which ends with no blast. ONE LANDING, as the blast above is: every enemy in the burst is
	// struck at the count the shot arrived with.
	if (bPierces && EndBurstRadiusCm > 0.0f && !bConsumedByAVoidAura && !SentBackBy.IsValid())
	{
		if (AActor* Firer = GetOwner())
		{
			const int32 LandedBefore = LandedContacts;
			const float ShotPercent = DamagePercent;
			DamagePercent = ShotPercent * EndBurstDamagePercent / 100.0f;
			bool bAnyLanded = false;
			TGuardValue<TOptional<FCataclysmStruckArea>> Bursting(
				BurstArea, FCataclysmStruckArea(GetActorLocation(), EndBurstRadiusCm));
			for (AActor* Target : UCataclysmTargeting::FindEnemiesInSphere(
					GetWorld(), Firer, GetActorLocation(), EndBurstRadiusCm))
			{
				if ((!bEndBurstStrikesAgain && AlreadyHit.Contains(Target)) || WasLandedOnByAnotherOfItsUse(Target)
					|| NeverStrikes.Contains(Target))
				{
					continue;
				}
				LandedContacts = LandedBefore;
				HitOne(Target);
				StruckWhereItStopped.Add(Target);
				if (LandedContacts > LandedBefore)
				{
					bAnyLanded = true;
					++EndBurstLandings;
				}
			}
			DamagePercent = ShotPercent;
			LandedContacts = LandedBefore + (bAnyLanded ? 1 : 0);
		}
	}

	// ONE LINE FOR EVERY SHOT A SKILL FIRED: WHO, WHICH ROW, FROM WHERE, HOW FAR IT WAS SENT AGAINST ITS SKILL'S RANGE,
	// HOW FAR IT GOT, AND WHY IT STOPPED. The owner's report of 2026-12-02, "Armor piercing bolt seems to have an
	// incredibly short range", could not be answered from the packaged log, which said nothing about a bolt's flight.
	// AT LOG AND NOT VERBOSE, so a packaged game writes it. NOT FOR A SHOT NO SKILL FIRED -- an enemy's own shot, a
	// test's -- whose range has no skill figure to be compared with. The distance is the flat one out to the furthest
	// point reached, the one a range is measured in, so a shot that came back reports how far out it got.
	if (ScaledRangeAtFireCm >= 0.0f)
	{
		UE_LOG(LogCataclysm, Log,
			TEXT("Projectile of '%s' (row %s) from %s, fired at (%.0f, %.0f, %.0f): sent %.0f cm of a skill range of %.0f "
				 "cm, flew %.0f cm out, and stopped because %s."),
			*GetNameSafe(GetOwner()), *FiringSkillRow.ToString(), *GetNameSafe(FiringSkill.Get()), StartedAt.X,
			StartedAt.Y, StartedAt.Z, TotalRangeCm, ScaledRangeAtFireCm, FVector::Dist2D(StartedAt, FurthestReached),
			StopReason);
	}

	// IT SPLITS AFTER ITS STOP HAS STRUCK, SO THE SWORDS KNOW WHOM IT STRUCK, AND BEFORE IT IS FINISHED, so the firing
	// skill lists the swords as its use's before it counts this one's finish and cannot end the use between the two.
	// AND A SHOT A ROW SPLINTERS SPLINTERS WHERE IT ENDED, at the same moment and by the same broadcast (DTH-STF-H-3,
	// 2026-12-14). See `SplintersAtEndInto`.
	bSplintersWhereItEnds = SplintersAtEndInto > 0 && !bIsASplitSword && !bSplitsWhereItStops && !bConsumedByAVoidAura
		&& !SentBackBy.IsValid() && StopReason != CataclysmProjectileStopReasons::CameBack;
	if (bSplitsWhereItStops || bSplintersWhereItEnds || bBouncesOnWhereItBroke)
	{
		OnSplit.Broadcast(this);
	}
	// THE WARNING GOES WHEN THE SHOT HAS COME DOWN, NOT WHEN IT WAS LET GO. Issue #3217.
	DismissLandingWarning();
	OnFinished.Broadcast(this);

	// Kept for a moment rather than destroyed here, so that whatever listened
	// can still read where it stopped in order to leave burning ground there.
	SetLifeSpan(CataclysmProjectileLingerSeconds);
}
