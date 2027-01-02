// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmBodyParts.h"
// For the character that is nobody's target. Issue #2860.
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

bool UCataclysmTargeting::IsInCone(const FVector& Origin, const FVector& Forward,
								   const FVector& Point, float RadiusCm,
								   float AngleDegrees)
{
	if (RadiusCm <= 0.0f)
	{
		return false;
	}

	FVector ToPoint = Point - Origin;
	ToPoint.Z = 0.0f;

	const float DistanceSquared = ToPoint.SizeSquared();
	if (DistanceSquared > RadiusCm * RadiusCm)
	{
		return false;
	}

	// A ring. Checked before normalising so that a target standing exactly on
	// the caster is inside a ring rather than falling out of it on a degenerate
	// direction vector.
	if (AngleDegrees >= 360.0f)
	{
		return true;
	}
	if (AngleDegrees <= 0.0f)
	{
		return false;
	}

	// Standing on the caster is inside any cone: there is no direction to
	// compare, and the alternative is that a point-blank enemy is immune.
	if (DistanceSquared <= UE_KINDA_SMALL_NUMBER)
	{
		return true;
	}

	FVector Facing = Forward;
	Facing.Z = 0.0f;
	if (!Facing.Normalize())
	{
		return false;
	}

	const float Cosine = FVector::DotProduct(Facing, ToPoint / FMath::Sqrt(DistanceSquared));

	// The written angle is the full width, so half of it is the limit either
	// side of the facing direction.
	return Cosine >= FMath::Cos(FMath::DegreesToRadians(AngleDegrees * 0.5f));
}

float UCataclysmTargeting::DistanceToTheBodyEdgeCm(float CentreDistanceCm, float BodyRadiusCm)
{
	return FMath::Max(0.0f, CentreDistanceCm - FMath::Max(0.0f, BodyRadiusCm));
}

bool UCataclysmTargeting::IsBodyInCone(const FVector& Origin, const FVector& Forward, const FVector& Point,
									   float BodyRadiusCm, float RadiusCm, float AngleDegrees, bool bToTheBodyEdge)
{
	// WHAT THE CENTRE'S TEST CALLS INSIDE STAYS INSIDE: a ring, a centre on the apex, a centre inside the angle.
	if (IsInCone(Origin, Forward, Point, RadiusCm, AngleDegrees))
	{
		return true;
	}
	if (BodyRadiusCm <= 0.0f || RadiusCm <= 0.0f || AngleDegrees <= 0.0f)
	{
		return false;
	}

	FVector ToPoint = Point - Origin;
	ToPoint.Z = 0.0f;
	const float DistanceSquared = ToPoint.SizeSquared();

	// THE REACH IS MEASURED TO THE CENTRE, ruling P7-c: a centre beyond the radius is outside, whatever is within.
	// EXCEPT FOR THE PLAYER'S OWN STRIKES, MEASURED TO THE BODY'S NEAR EDGE: the owner's ruling of 2026-12-09.
	const float Distance = FMath::Sqrt(DistanceSquared);
	if ((bToTheBodyEdge ? DistanceToTheBodyEdgeCm(Distance, BodyRadiusCm) : Distance) > RadiusCm)
	{
		return false;
	}

	// A BODY THE APEX STANDS INSIDE IS INSIDE ANY CONE. An enemy pressed against the character has no direction worth
	// comparing; the alternative is that the closest enemy of all is the one a narrow swing cannot reach.
	if (DistanceSquared <= BodyRadiusCm * BodyRadiusCm)
	{
		return true;
	}

	FVector Facing = Forward;
	Facing.Z = 0.0f;
	if (!Facing.Normalize())
	{
		return false;
	}

	// THE NEARER OF THE CONE'S TWO EDGES is the one on the body's own side of the facing, which the sign of the cross
	// product's height says. The edge is the facing turned by half the written angle toward that side.
	const float HalfRadians = FMath::DegreesToRadians(FMath::Min(AngleDegrees, 360.0f) * 0.5f);
	const float Side = FVector::CrossProduct(Facing, ToPoint).Z >= 0.0f ? 1.0f : -1.0f;
	const float EdgeCos = FMath::Cos(HalfRadians);
	const float EdgeSin = FMath::Sin(HalfRadians) * Side;
	const FVector Edge(Facing.X * EdgeCos - Facing.Y * EdgeSin, Facing.X * EdgeSin + Facing.Y * EdgeCos, 0.0f);

	// MEASURED TO THE EDGE, A CENTRE INSIDE THE ANGLE IS INSIDE: the reach test above has said some of the body is
	// within the radius, and the centre's own direction is inside the angle. `IsInCone` asked at the centre's own
	// distance is the angle alone.
	if (bToTheBodyEdge && IsInCone(Origin, Forward, Point, Distance + 1.0f, AngleDegrees))
	{
		return true;
	}

	// THE NEAREST POINT OF THAT EDGE TO THE CENTRE. Behind the apex it is the apex, which the test above has already
	// answered. Ahead of it, it is never past the edge's far end when the centre is within the radius; measured to the
	// body's edge the centre may be beyond it, so the point is held to the edge's far end, which leaves the centre's
	// measure unchanged.
	const float Along = FMath::Min(FVector::DotProduct(ToPoint, Edge), RadiusCm);
	if (Along <= 0.0f)
	{
		return false;
	}
	return (ToPoint - Edge * Along).SizeSquared() <= BodyRadiusCm * BodyRadiusCm;
}

float UCataclysmTargeting::BodyRadiusOf(const AActor* Actor)
{
	return IsValid(Actor) ? FMath::Max(0.0f, Actor->GetSimpleCollisionRadius()) : 0.0f;
}

float UCataclysmTargeting::BodyRadiusToward(const AActor* Actor, const FVector& From)
{
	const ACataclysmSiegeWeaponCharacter* const Weapon = Cast<ACataclysmSiegeWeaponCharacter>(Actor);
	return Weapon ? Weapon->EdgeTowardCm(From) : BodyRadiusOf(Actor);
}

bool UCataclysmTargeting::IsActorInCone(const FVector& Origin, const FVector& Forward, const AActor* Actor,
										float RadiusCm, float AngleDegrees, bool bToTheBodyEdge)
{
	return IsValid(Actor)
		&& IsBodyInCone(Origin, Forward, Actor->GetActorLocation(), BodyRadiusToward(Actor, Origin), RadiusCm, AngleDegrees,
						bToTheBodyEdge);
}

bool UCataclysmTargeting::IsInLine(const FVector& Start, const FVector& End,
								   const FVector& Point, float HalfWidthCm)
{
	if (HalfWidthCm <= 0.0f)
	{
		return false;
	}

	FVector Segment = End - Start;
	Segment.Z = 0.0f;

	FVector ToPoint = Point - Start;
	ToPoint.Z = 0.0f;

	const float LengthSquared = Segment.SizeSquared();
	if (LengthSquared <= UE_KINDA_SMALL_NUMBER)
	{
		// A line with no length is a circle at its start.
		return ToPoint.SizeSquared() <= HalfWidthCm * HalfWidthCm;
	}

	// Clamped, so a point past either end is measured from that end rather than
	// from an imaginary extension of the line. Without the clamp a charge would
	// hit an enemy standing well behind the character.
	const float Along = FMath::Clamp(
		FVector::DotProduct(ToPoint, Segment) / LengthSquared, 0.0f, 1.0f);

	const FVector Nearest = Segment * Along;
	return (ToPoint - Nearest).SizeSquared() <= HalfWidthCm * HalfWidthCm;
}

UAbilitySystemComponent* UCataclysmTargeting::AbilitySystemOf(const AActor* Actor)
{
	// Through the globals rather than by searching for a component, because the
	// player's ability system lives on the player state and not on the pawn.
	return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
}

float UCataclysmTargeting::MetresBetween(const AActor* From, const AActor* To)
{
	if (!From || !To)
	{
		return -1.0f;
	}
	return FVector::Dist(From->GetActorLocation(), To->GetActorLocation())
		/ 100.0f;
}

bool UCataclysmTargeting::MatchesAttitude(const AActor* Actor, const AActor* Instigator,
										  ETeamAttitude::Type Wanted)
{
	if (!IsValid(Actor) || Actor == Instigator)
	{
		return false;
	}

	// It must be something that can hold damage at all, whichever side it is on.
	// This is what keeps scenery out of both searches: a wall is not an enemy,
	// and it is not an ally an aura can buff either.
	if (!AbilitySystemOf(Actor))
	{
		return false;
	}

	// A DEAD CHARACTER IS NEITHER AN ENEMY NOR AN ALLY. Asked here rather than
	// in each of the four Find functions, because this is the one place both
	// questions are already asked together.
	//
	// WHAT IT FIXES IS MEASURED, NOT HYPOTHETICAL. Issue #570 recorded a play
	// session in which fifty-six attacks over seventy seconds landed on a player
	// whose health had already reached zero, each dealing exactly nothing,
	// because the creature attacking had no way to ask whether its target was
	// still worth attacking. It applies to the enemy side as well, for the one
	// tick a corpse exists before it is destroyed.
	//
	// A DEAD CHARACTER CAN STILL BE THE INSTIGATOR of something already in
	// flight -- a projectile outlives the caster -- so this filters what a search
	// FINDS and says nothing about who ran it.
	if (UCataclysmSkillEffects::IsDead(Actor))
	{
		return false;
	}

	// AND NOBODY'S TARGET IS NEITHER AN ENEMY NOR AN ALLY, whoever asks and whatever their side: Demonic Guide's guide.
	// Issue #2860, the owner's play-test of 2026-11-23: "My minions are constantly trying to attack him." Here, beside
	// the dead, so a minion's and a thrall's choice of target (`UCataclysmTargetCandidates`), every skill's search,
	// the click and the floor rules that sweep as the player -- Epidemic's chain among them -- all pass it over, and
	// so does a creature's search for allies, which Infernal Sacrifice eats from.
	if (IsNeverATarget(Actor))
	{
		return false;
	}

	// No instigator means no side to compare against. A hostile search then
	// returns everything, which is what a hazard belonging to nobody should do;
	// a friendly search returns nothing, because nothing can be an ally of no
	// one.
	if (!Instigator)
	{
		return Wanted == ETeamAttitude::Hostile;
	}

	return UCataclysmTeams::AttitudeBetween(Instigator, Actor) == Wanted;
}

bool UCataclysmTargeting::IsHostileTo(const AActor* Actor, const AActor* Instigator)
{
	return MatchesAttitude(Actor, Instigator, ETeamAttitude::Hostile);
}

bool UCataclysmTargeting::IsFriendlyTo(const AActor* Actor, const AActor* Instigator)
{
	return MatchesAttitude(Actor, Instigator, ETeamAttitude::Friendly);
}

bool UCataclysmTargeting::IsNeverATarget(const AActor* Actor)
{
	const ACataclysmCharacterBase* Character = Cast<ACataclysmCharacterBase>(Actor);
	return Character && Character->IsNeverATarget();
}

TArray<AActor*> UCataclysmTargeting::FindEveryoneInLine(
	const UWorld* World, const AActor* Origin, const FVector& Start,
	const FVector& End, float HalfWidthCm)
{
	// THE SAME SPHERE FindEnemiesInLine USES, around the middle of the segment
	// rather than around Start, so one overlap covers the whole line.
	const FVector Middle = (Start + End) * 0.5f;
	const float SearchRadius = FVector::Dist(Start, End) * 0.5f + HalfWidthCm;

	return Gather(World, Origin, Middle, SearchRadius, /*MaxTargets=*/0,
		ETeamAttitude::Hostile,
		[&](const FVector& Point)
		{
			return IsInLine(Start, End, Point, HalfWidthCm);
		},
		/*bEveryone=*/true);
}

TArray<AActor*> UCataclysmTargeting::Gather(
	const UWorld* World, const AActor* Instigator, const FVector& Origin,
	float SearchRadiusCm, int32 MaxTargets, ETeamAttitude::Type Wanted,
	TFunctionRef<bool(const FVector&)> Predicate, bool bEveryone)
{
	TArray<AActor*> Found;
	if (!World || SearchRadiusCm <= 0.0f)
	{
		return Found;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmSkillTargets), /*bInTraceComplex=*/false);
	if (Instigator && !bEveryone)
	{
		// A SEARCH THAT TAKES NO SIDE KEEPS THE INSTIGATOR IN. The Hellhound's
		// burning lane is the one thing that must be able to reach the creature
		// that made it, so the collision query cannot be told to ignore it.
		Query.AddIgnoredActor(Instigator);
	}

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(
		Overlaps, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(SearchRadiusCm), Query);

	// WHETHER THIS SEARCH TAKES A BODY IT REACHES.
	const auto IsWanted = [&](AActor* Actor)
	{
		// TAKING NO SIDE STILL REFUSES SCENERY AND THE DEAD, which is what
		// MatchesAttitude asks first and what a bare `bEveryone` would have
		// dropped along with the question of sides.
		// AND NOBODY'S TARGET, AS `MatchesAttitude` REFUSES IT. Issue #2860: a Hellhound's burning lane does not find
		// Demonic Guide's guide either.
		const bool bWanted = bEveryone
			? (IsValid(Actor) && AbilitySystemOf(Actor) != nullptr
			   && !UCataclysmSkillEffects::IsDead(Actor) && !IsNeverATarget(Actor))
			: MatchesAttitude(Actor, Instigator, Wanted);
		return bWanted && Predicate(Actor->GetActorLocation());
	};

	// One entry per actor, which may have more than one body in the scene; without this a single enemy could be hit
	// twice by one swing.
	TSet<AActor*> Seen;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		bool bSeen = false;
		Seen.Add(Actor, &bSeen);
		if (!bSeen && IsWanted(Actor))
		{
			Found.Add(Actor);
		}
	}

	// AND THE CHARACTERS WHOSE CAPSULE IS OUTSIDE AND WHOSE ARM, LEG OR TAIL IS NOT. Issue #3032: the body parts are in no
	// physics scene, so they are asked here. The exact test comes last, because it costs the most.
	if (UCataclysmBodyParts* Parts = UCataclysmBodyParts::In(World))
	{
		for (const UCataclysmBodyParts::FNear& Near : Parts->MayReachInto(Origin, SearchRadiusCm))
		{
			if (!Seen.Contains(Near.Character) && (bEveryone || Near.Character != Instigator) && IsWanted(Near.Character)
				&& Parts->Touches(Near, Origin, SearchRadiusCm))
			{
				Found.Add(Near.Character);
			}
		}
	}

	Found.Sort([&Origin](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Origin)
			 < FVector::DistSquared(B.GetActorLocation(), Origin);
	});

	if (MaxTargets > 0 && Found.Num() > MaxTargets)
	{
		Found.SetNum(MaxTargets);
	}

	return Found;
}

TArray<AActor*> UCataclysmTargeting::FindEnemiesInMarkedLane(
	const UWorld* World, const AActor* Instigator, const FVector& Start, const FVector& End, float HalfWidthCm)
{
	TArray<AActor*> Found = FindEnemiesInLine(World, Instigator, Start, End, HalfWidthCm);
	const FVector Way = (End - Start).GetSafeNormal2D();
	const double Length = FVector::Dist2D(Start, End);
	Found.RemoveAll([&](const AActor* One)
	{
		const double Along = FVector::DotProduct(One->GetActorLocation() - Start, Way);
		return Along < 0.0 || Along > Length;
	});
	return Found;
}

TArray<AActor*> UCataclysmTargeting::FindEnemiesInSphere(
	const UWorld* World, const AActor* Instigator, const FVector& Origin,
	float RadiusCm, int32 MaxTargets)
{
	// The overlap has already applied the radius, so the predicate accepts
	// everything it returns.
	return Gather(World, Instigator, Origin, RadiusCm, MaxTargets, ETeamAttitude::Hostile,
				  [](const FVector&) { return true; });
}

TArray<AActor*> UCataclysmTargeting::FindAlliesInSphere(
	const UWorld* World, const AActor* Instigator, const FVector& Origin,
	float RadiusCm, int32 MaxTargets)
{
	return Gather(World, Instigator, Origin, RadiusCm, MaxTargets, ETeamAttitude::Friendly,
				  [](const FVector&) { return true; });
}

TArray<AActor*> UCataclysmTargeting::FindEnemiesInCone(
	const UWorld* World, const AActor* Instigator, const FVector& Origin,
	const FVector& Forward, float RadiusCm, float AngleDegrees, int32 MaxTargets, bool bToTheBodyEdge)
{
	// THE BODY COUNTS, SO THE TEST NEEDS THE ACTOR AND NOT ONLY ITS LOCATION. Issue #2870. `Gather`'s predicate is
	// handed a location, so the sphere is gathered with no limit and no shape, which keeps its nearest-first order;
	// the cone is applied here, and the limit after it, which is the order `Gather` itself keeps: sorted, shaped, then
	// cut, so a limit of one is the nearest enemy INSIDE the cone and never the nearest one outside it.
	TArray<AActor*> Found = Gather(World, Instigator, Origin, RadiusCm, /*MaxTargets=*/0, ETeamAttitude::Hostile,
		[](const FVector&)
		{
			return true;
		});

	// `RemoveAll` KEEPS THE ORDER OF WHAT IT LEAVES, so the nearest-first sort survives it.
	Found.RemoveAll([&](const AActor* One)
	{
		return !IsActorInCone(Origin, Forward, One, RadiusCm, AngleDegrees, bToTheBodyEdge);
	});

	if (MaxTargets > 0 && Found.Num() > MaxTargets)
	{
		Found.SetNum(MaxTargets);
	}
	return Found;
}

namespace CataclysmTargetingLines
{
	/** Whether the line strikes `Actor`: by its middle, but a weapon of War's siege, which is up to eight metres long, by its blocks. */
	bool Strikes(const FVector& Start, const FVector& End, const AActor& Actor, float HalfWidthCm)
	{
		const ACataclysmSiegeWeaponCharacter* const Weapon = Cast<ACataclysmSiegeWeaponCharacter>(&Actor);
		return Weapon ? Weapon->IsTouchedByALine(Start, End, HalfWidthCm)
					  : UCataclysmTargeting::IsInLine(Start, End, Actor.GetActorLocation(), HalfWidthCm);
	}

	/** How far from `Start` it is met, squared: at its middle, and a weapon at its edge. */
	double MetAtSquared(const FVector& Start, const AActor& Actor)
	{
		const ACataclysmSiegeWeaponCharacter* const Weapon = Cast<ACataclysmSiegeWeaponCharacter>(&Actor);
		return Weapon ? FMath::Square(FVector::Dist2D(Start, Weapon->GetActorLocation()) - Weapon->EdgeTowardCm(Start))
					  : FVector::DistSquared(Actor.GetActorLocation(), Start);
	}
}

TArray<AActor*> UCataclysmTargeting::FindEnemiesInLine(
	const UWorld* World, const AActor* Instigator, const FVector& Start,
	const FVector& End, float HalfWidthCm, int32 MaxTargets)
{
	// Overlapped around the MIDDLE of the segment rather than around Start, so
	// one sphere covers the whole line. Its radius is half the length plus the
	// width, which is the smallest sphere that can.
	const FVector Middle = (Start + End) * 0.5f;
	const float SearchRadius = FVector::Dist(Start, End) * 0.5f + HalfWidthCm;

	// SHAPED HERE AND NOT BY `Gather`, whose predicate is handed a place and not the actor.
	TArray<AActor*> Found = Gather(World, Instigator, Middle, SearchRadius, /*MaxTargets=*/0,
		ETeamAttitude::Hostile,
		[](const FVector&)
		{
			return true;
		});
	Found.RemoveAll([&](const AActor* One)
	{
		return !CataclysmTargetingLines::Strikes(Start, End, *One, HalfWidthCm);
	});

	// Re-sorted from the START of the line rather than from its middle, because
	// a piercing projectile has to hit in the order it passes through.
	Found.Sort([&Start](const AActor& A, const AActor& B)
	{
		return CataclysmTargetingLines::MetAtSquared(Start, A) < CataclysmTargetingLines::MetAtSquared(Start, B);
	});

	if (MaxTargets > 0 && Found.Num() > MaxTargets)
	{
		Found.SetNum(MaxTargets);
	}

	return Found;
}
