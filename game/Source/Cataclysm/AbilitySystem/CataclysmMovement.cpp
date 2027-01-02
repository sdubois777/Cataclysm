// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMovement.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"

namespace CataclysmMovementPlaces
{
/** How far from an open edge a body's middle is put, so none of the body is inside the edge. */
float InsideTheEdgeCm(const AActor* Mover)
{
	// NEVER HALF A CELL OR MORE: ground one cell wide still has a middle.
	return FMath::Min(UCataclysmTargeting::BodyRadiusOf(Mover) + 2.0f, 190.0f);
}

/**
 * Whether `Mover`'s capsule, put at `At`, would be inside a living hostile creature's. No for a mover with no capsule. Of a weapon of War's
 * siege its blocks are asked, which are longer than its capsule (`BodyRadiusToward`).
 */
bool WouldOverlapAnEnemy(const AActor* Mover, const FVector& At)
{
	const ACharacter* Body = Cast<ACharacter>(Mover);
	const UWorld* World = Mover ? Mover->GetWorld() : nullptr;
	if (!Body || !World || !Body->GetCapsuleComponent())
	{
		return false;
	}
	const float MyRadius = Body->GetCapsuleComponent()->GetScaledCapsuleRadius();
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Mover, At, MyRadius + 200.0f))
	{
		if (!UCataclysmSkillEffects::IsDead(Enemy)
			&& FVector::Dist2D(At, Enemy->GetActorLocation()) < MyRadius + UCataclysmTargeting::BodyRadiusToward(Enemy, At))
		{
			return true;
		}
	}
	return false;
}

/**
 * The first place `MayStand` allows on the way back along the ground from `Ended` toward `LineStart`: `Ended` itself, then
 * 10 cm a step, and `LineStart` last. `WithNone` when it allows none of them. Moves nothing.
 */
template <typename FMayStand>
FVector FirstPlaceBack(const FVector& Ended, const FVector& LineStart, const FVector& WithNone, const FMayStand& MayStand)
{
	const FVector Toward = FVector(LineStart.X - Ended.X, LineStart.Y - Ended.Y, 0.0f);
	const float Length = Toward.Size();
	const FVector Back = Length > 0.0f ? Toward / Length : FVector::ZeroVector;
	for (float Walked = 0.0f;; Walked += 10.0f)
	{
		const FVector At = Ended + Back * FMath::Min(Walked, Length);
		if (MayStand(At))
		{
			return At;
		}
		// `LineStart` ITSELF IS THE LAST, whatever part of a step is left to it. Until 2027-01-01 it was passed over unless it lay within 1 cm of a
		// whole step: whoever stood close to an enemy and moved at it was then left inside it.
		if (!(Walked < Length))
		{
			return WithNone;
		}
	}
}

/**
 * Where `Mover`, put at `Ended`, stands clear of every living hostile creature's body: the first such place on the way
 * back toward `LineStart`. `Ended` itself when it is clear there, when no place on the way is, or when the mover has no
 * capsule. Moves nothing.
 */
FVector ClearOfEnemies(const AActor* Mover, const FVector& Ended, const FVector& LineStart)
{
	return FirstPlaceBack(Ended, LineStart, /*WithNone=*/Ended,
						  [Mover](const FVector& At)
						  {
							  // AND WITH GROUND UNDER IT: the way back may cross a break in the ground.
							  return !WouldOverlapAnEnemy(Mover, At)
								  && (!Mover || UCataclysmMovement::IsOnGround(Mover->GetWorld(), At));
						  });
}

/** The feet of `Creature` at the mover's own height, where a move beside it aims. */
FVector FeetOf(const AActor* Creature, const AActor* Mover)
{
	return FVector(Creature->GetActorLocation().X, Creature->GetActorLocation().Y, Mover->GetActorLocation().Z);
}

/**
 * Whether the world finds `Mover` room at `Spot`, moving `Spot` to the nearest place that has it: `FindTeleportSpot`
 * leaves a free place as it is, moves a blocked one to the nearest free place, and answers false with none near.
 */
bool FindRoom(const AActor* Mover, FVector& Spot)
{
	return Mover->GetWorld()->FindTeleportSpot(Mover, Spot, Mover->GetActorRotation());
}

/** `Spot` beside `Creature`: at its feet, out of every enemy's body back toward the mover, with room. False with none. */
bool RoomBeside(const AActor* Mover, const AActor* Creature, FVector& Spot)
{
	Spot = ClearOfEnemies(Mover, FeetOf(Creature, Mover), Mover->GetActorLocation());
	return FindRoom(Mover, Spot);
}

/** `Spot` behind `Creature`, with room, then out of any other enemy's body. False with no room behind it. */
bool RoomBehind(const AActor* Mover, const AActor* Creature, FVector& Spot)
{
	Spot = UCataclysmMovement::SpotBehind(Mover, Creature);
	if (!FindRoom(Mover, Spot))
	{
		return false;
	}
	// A CREATURE WITH ITS BACK TO THE DEPTH HAS NO ROOM BEHIND IT, and the mover is put beside it.
	if (!UCataclysmMovement::IsOnGround(Mover->GetWorld(), Spot))
	{
		return false;
	}
	// OUT OF ANY OTHER ENEMY STANDING THERE, further behind the creature rather than toward it.
	const FVector FurtherBehind = Spot + (Spot - Creature->GetActorLocation()).GetSafeNormal2D() * 1000.0f;
	Spot = ClearOfEnemies(Mover, Spot, FurtherBehind);
	return true;
}

/** Put `Mover` at `Spot`, unswept, and turned to face `Creature`, which is what being behind it is for. */
void StandFacing(AActor* Mover, const AActor* Creature, const FVector& Spot)
{
	Mover->SetActorLocation(Spot, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	const FVector Toward = Creature->GetActorLocation() - Mover->GetActorLocation();
	if (!Toward.IsNearlyZero())
	{
		Mover->SetActorRotation(FRotator(0.0f, Toward.Rotation().Yaw, 0.0f));
	}
}

/** Put `Mover` at `Creature`'s feet, unswept, and then out of every enemy's body back toward where it stood. NOTES NOTHING. */
void StandBeside(AActor* Mover, const AActor* Creature)
{
	const FVector From = Mover->GetActorLocation();
	Mover->SetActorLocation(FeetOf(Creature, Mover), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	UCataclysmMovement::StepOutOfEnemies(Mover, From);
}
}

bool UCataclysmMovement::StepOutOfEnemies(AActor* Mover, const FVector& LineStart)
{
	if (!Mover)
	{
		return false;
	}
	const FVector Ended = Mover->GetActorLocation();
	const FVector Clear = CataclysmMovementPlaces::ClearOfEnemies(Mover, Ended, LineStart);
	if (Clear == Ended)
	{
		return false;
	}
	Mover->SetActorLocation(Clear, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	return true;
}

bool UCataclysmMovement::ClearsBodies(const AActor* Mover)
{
	const ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Mover);
	return Base && Base->GetGenericTeamId() == UCataclysmTeams::IdFor(ECataclysmTeam::Players);
}

void UCataclysmMovement::BlinkThroughEnemies(AActor* Mover, const FVector& Delta, bool bCrossesTheEdge)
{
	ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Mover);
	const auto Move = [&Delta, bCrossesTheEdge](AActor* Who)
	{
		if (bCrossesTheEdge)
		{
			LeapWithoutSticking(Who, Delta);
		}
		else
		{
			MoveWithoutSticking(Who, Delta);
		}
	};
	if (!Base)
	{
		Move(Mover);
		return;
	}
	const FVector From = Base->GetActorLocation();
	Base->SetMovesThroughHostiles(true);
	Move(Base);
	Base->SetMovesThroughHostiles(false);
	StepOutOfEnemies(Base, From);
}

void UCataclysmMovement::BlinkThroughEnemiesAutomatically(AActor* Mover, const FVector& Delta)
{
	if (!Mover)
	{
		return;
	}
	const FVector From = Mover->GetActorLocation();
	BlinkThroughEnemies(Mover, Delta);
	const FVector Ended = Mover->GetActorLocation();
	if (AutomaticMoveMayEndAt(Mover, Ended))
	{
		return;
	}
	// BACK ALONG THE LINE to the last place such a move may end at, out of every enemy's body too, and with none to where
	// the mover stood. The sweep passed over the whole line, so no wall stands on it.
	const FVector Place = CataclysmMovementPlaces::FirstPlaceBack(Ended, From, /*WithNone=*/From,
		[Mover](const FVector& At)
		{
			return AutomaticMoveMayEndAt(Mover, At) && !CataclysmMovementPlaces::WouldOverlapAnEnemy(Mover, At);
		});
	Mover->SetActorLocation(Place, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
}

void UCataclysmMovement::BringBackFromWhereItMayNotEnd(AActor* Mover, const FVector& From)
{
	const FVector Ended = Mover ? Mover->GetActorLocation() : From;
	if (!Mover || Ended.Equals(From))
	{
		return;
	}
	// ASKED FROM WHERE IT BEGAN, because leaving an arena is asked of a character that stands inside it.
	Mover->SetActorLocation(From, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	if (AutomaticMoveMayEndAt(Mover, Ended))
	{
		Mover->SetActorLocation(Ended, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}
	NoteRelocatedInstantly(Mover, Ended);
}

void UCataclysmMovement::PlaceBeside(AActor* Mover, const AActor* Creature)
{
	if (!Mover || !Creature)
	{
		return;
	}
	const FVector From = Mover->GetActorLocation();
	CataclysmMovementPlaces::StandBeside(Mover, Creature);
	NoteRelocatedInstantly(Mover, From);
}

bool UCataclysmMovement::CanSee(const AActor* Mover, const AActor* Creature)
{
	const UWorld* World = Mover ? Mover->GetWorld() : nullptr;
	if (!World || !Creature)
	{
		return false;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmMoveSight), /*bInTraceComplex=*/false, Mover);
	Query.AddIgnoredActor(Creature);
	FHitResult Blocked;
	return !World->LineTraceSingleByChannel(Blocked, Mover->GetActorLocation(), Creature->GetActorLocation(),
											ECC_Visibility, Query);
}

bool UCataclysmMovement::PlaceBesideInSight(AActor* Mover, const AActor* Creature)
{
	// THE PLACE FIRST AND THE MOVE LAST, so a creature passed over moves nobody, not even there and back: that would
	// begin the mover's standing-still clock again.
	FVector Spot;
	if (!MayBePlacedBesideInSight(Mover, Creature, Spot))
	{
		return false;
	}
	const FVector From = Mover->GetActorLocation();
	Mover->SetActorLocation(Spot, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	NoteRelocatedInstantly(Mover, From);
	return true;
}

bool UCataclysmMovement::MayBePlacedBesideInSight(const AActor* Mover, const AActor* Creature, FVector& OutSpot)
{
	return CanSee(Mover, Creature) && CataclysmMovementPlaces::RoomBeside(Mover, Creature, OutSpot)
		&& AutomaticMoveMayEndAt(Mover, OutSpot, Creature);
}

bool UCataclysmMovement::AutomaticMoveMayEndAt(const AActor* Player, const FVector& Spot, const AActor* Creature)
{
	if (!Player)
	{
		return false;
	}
	const ACataclysmDungeonGameMode* Floor = ACataclysmDungeonGameMode::InWorld(Player->GetWorld());
	return !(Floor && Floor->APlayerWouldFallAt(Spot)) && IsOnGround(Player->GetWorld(), Spot)
		&& !ACataclysmOneOnOneArena::WouldBeLeft(Player, Spot)
		&& !(Creature && ACataclysmOneOnOneArena::WouldBeLeft(Player, Creature->GetActorLocation()));
}

FVector UCataclysmMovement::SpotBehind(const AActor* Mover, const AActor* Creature)
{
	if (!Mover || !Creature)
	{
		return Mover ? Mover->GetActorLocation() : FVector::ZeroVector;
	}
	// OPPOSITE THE CREATURE'S FACING, ALONG THE GROUND. A creature facing straight up or down (no ground facing) is
	// read as facing the mover, so "behind" is its far side from the mover.
	FVector Facing = Creature->GetActorForwardVector();
	Facing.Z = 0.0f;
	if (!Facing.Normalize())
	{
		Facing = FVector(Mover->GetActorLocation().X - Creature->GetActorLocation().X,
						 Mover->GetActorLocation().Y - Creature->GetActorLocation().Y, 0.0f);
		if (!Facing.Normalize())
		{
			Facing = FVector::ForwardVector;
		}
	}
	// ASKED FROM FAR BEHIND IT: a siege weapon is longer one way than the other, and its edge there is the one to stand before.
	const float Apart = UCataclysmTargeting::BodyRadiusOf(Mover)
		+ UCataclysmTargeting::BodyRadiusToward(Creature, Creature->GetActorLocation() - Facing * 2000.0f) + BehindGapCm;
	const FVector Behind = Creature->GetActorLocation() - Facing * Apart;
	return FVector(Behind.X, Behind.Y, Mover->GetActorLocation().Z);
}

void UCataclysmMovement::PlaceBehind(AActor* Mover, const AActor* Creature)
{
	if (!Mover || !Mover->GetWorld() || !Creature)
	{
		return;
	}
	// ROOM FIRST. With no room near the place behind it at all the mover is put beside the creature instead, AND THAT IS NOT
	// NOTED HERE EITHER: the caller notes the move, once. Until 2026-12-21 it went by `PlaceBeside`, which notes it too, and a
	// move noted twice is counted as that much ground walked.
	FVector Spot = Mover->GetActorLocation();
	if (!CataclysmMovementPlaces::RoomBehind(Mover, Creature, Spot))
	{
		CataclysmMovementPlaces::StandBeside(Mover, Creature);
		return;
	}
	CataclysmMovementPlaces::StandFacing(Mover, Creature, Spot);
}

bool UCataclysmMovement::PlaceBehindInSight(AActor* Mover, const AActor* Creature)
{
	if (!CanSee(Mover, Creature))
	{
		return false;
	}
	// BEHIND IT, OR BESIDE IT WITH NO ROOM BEHIND, as `PlaceBehind` puts the mover. AND ROOM ASKED LAST AS WELL, since a
	// place moved out of another enemy's body has not been asked it. The place first and the move last, as above.
	const FVector From = Mover->GetActorLocation();
	FVector Spot = From;
	const bool bRoom = (CataclysmMovementPlaces::RoomBehind(Mover, Creature, Spot)
						&& CataclysmMovementPlaces::FindRoom(Mover, Spot))
		|| CataclysmMovementPlaces::RoomBeside(Mover, Creature, Spot);
	if (!bRoom || !AutomaticMoveMayEndAt(Mover, Spot, Creature))
	{
		return false;
	}
	CataclysmMovementPlaces::StandFacing(Mover, Creature, Spot);
	NoteRelocatedInstantly(Mover, From);
	return true;
}

bool UCataclysmMovement::MoveWithoutSticking(AActor* Actor, const FVector& Delta, FHitResult* OutHit)
{
	if (OutHit)
	{
		*OutHit = FHitResult();
	}
	if (!Actor || Delta.IsNearlyZero())
	{
		return false;
	}
	// A CREATURE NOTHING CAN MOVE ENDS EVERY PUSH WHERE IT BEGAN.
	if (const ACataclysmCharacterBase* Fixed = Cast<ACataclysmCharacterBase>(Actor); Fixed && Fixed->NothingMovesIt())
	{
		return false;
	}
	// NOT ON FOOT: a leap, a charge, a shove, a pull or a drag. The steps before it are counted first, and it is not.
	CountStepsHere(Actor);
	ON_SCOPE_EXIT
	{
		const ACataclysmCharacterBase* Moved = Cast<ACataclysmCharacterBase>(Actor);
		UCataclysmAbilitySystemComponent* Its =
			Moved ? Cast<UCataclysmAbilitySystemComponent>(Moved->GetAbilitySystemComponent()) : nullptr;
		if (Its && Its->AreStepsCounted())
		{
			Its->CountStepsTo(Actor->GetActorLocation(), /*bOnFoot=*/false);
			Its->bMovedNotOnFootSinceTheLastSample = true;
		}
	};
	FHitResult Hit;
	const ACharacter* Character = Cast<ACharacter>(Actor);
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (Movement && Movement->UpdatedComponent)
	{
		Movement->SafeMoveUpdatedComponent(Delta, Actor->GetActorQuat(), /*bSweep=*/true, Hit);
	}
	else
	{
		Actor->AddActorWorldOffset(Delta, /*bSweep=*/true, &Hit);
	}
	if (OutHit)
	{
		*OutHit = Hit;
	}
	if (!Hit.bBlockingHit)
	{
		return false;
	}
	// A BODY IS OF THE PAWN'S KIND, whichever side it is on, and nothing else in the game is.
	const UPrimitiveComponent* StoppedBy = Hit.GetComponent();
	return !StoppedBy || StoppedBy->GetCollisionObjectType() != ECC_Pawn;
}

void UCataclysmMovement::CountStepsHere(AActor* Character, const bool bStart)
{
	const ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Character);
	UCataclysmAbilitySystemComponent* Cataclysm =
		Base ? Cast<UCataclysmAbilitySystemComponent>(Base->GetAbilitySystemComponent()) : nullptr;
	if (Cataclysm && (bStart || Cataclysm->AreStepsCounted()))
	{
		Cataclysm->CountStepsTo(Base->GetActorLocation(), !Cataclysm->bCarriedAtTheLastSample
															  && !UCataclysmMovementSkill::IsCarriedByASkill(Base));
	}
}

FVector UCataclysmMovement::NearestGround(const UWorld* World, const FVector& Point, float InsideCm)
{
	const ACataclysmDungeonFloor* Floor = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	return Floor ? Floor->NearestGroundTo(Point, InsideCm) : Point;
}

FVector UCataclysmMovement::GroundRound(const UWorld* World, const FVector& Centre, float LeastCm, float MostCm)
{
	const ACataclysmDungeonFloor* Floor = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	FVector Farthest = Centre;
	double FarthestCm = -1.0;
	for (int32 Draw = 0; Draw < GroundRoundDraws; ++Draw)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Away = FMath::FRandRange(LeastCm, MostCm);
		const FVector Where(Centre.X + Away * FMath::Cos(Angle), Centre.Y + Away * FMath::Sin(Angle), Centre.Z);
		if (!Floor || Floor->HasGroundUnder(Where))
		{
			return Where;
		}
		const FVector Ground = Floor->NearestGroundTo(Where, 0.0f);
		const double Cm = FVector::DistSquared2D(Ground, Centre);
		if (Cm > FarthestCm)
		{
			FarthestCm = Cm;
			Farthest = Ground;
		}
	}
	return Farthest;
}

bool UCataclysmMovement::IsOnGround(const UWorld* World, const FVector& Point)
{
	const ACataclysmDungeonFloor* Floor = ACataclysmDungeonFloor::FindWithAnOpenEdge(World);
	return !Floor || Floor->HasGroundUnder(Point);
}

bool UCataclysmMovement::HasADepth(const UWorld* World)
{
	return ACataclysmDungeonFloor::FindWithAnOpenEdge(World) != nullptr;
}

bool UCataclysmMovement::LandingInReach(const AActor* Mover, const FVector& From, float ReachCm, FVector& InOutEnd)
{
	const ACataclysmDungeonFloor* Floor = Mover ? ACataclysmDungeonFloor::FindWithAnOpenEdge(Mover->GetWorld()) : nullptr;
	if (!Floor)
	{
		return true;
	}
	const float Inside = CataclysmMovementPlaces::InsideTheEdgeCm(Mover);
	if (!Floor->IsOverTheDepth(InOutEnd, Inside))
	{
		return true;
	}
	InOutEnd = Floor->NearestGroundTo(InOutEnd, Inside, &From, ReachCm);
	return FVector::Dist2D(From, InOutEnd) >= LeastLeapCm;
}

void UCataclysmMovement::LetCrossTheEdge(AActor* Actor, bool bMayCross)
{
	const ACataclysmDungeonFloor* Floor = Actor ? ACataclysmDungeonFloor::FindWithAnOpenEdge(Actor->GetWorld()) : nullptr;
	UPrimitiveComponent* Body = Actor ? Cast<UPrimitiveComponent>(Actor->GetRootComponent()) : nullptr;
	if (Floor && Floor->OpenGround() && Body)
	{
		Body->IgnoreComponentWhenMoving(Floor->OpenGround()->Edge, bMayCross);
	}
}

bool UCataclysmMovement::LeapWithoutSticking(AActor* Actor, const FVector& Delta)
{
	const ACataclysmDungeonFloor* Floor = Actor ? ACataclysmDungeonFloor::FindWithAnOpenEdge(Actor->GetWorld()) : nullptr;
	if (!Floor)
	{
		return MoveWithoutSticking(Actor, Delta);
	}
	const FVector Began = Actor->GetActorLocation();
	LetCrossTheEdge(Actor, true);
	const bool bStopped = MoveWithoutSticking(Actor, Delta);
	LetCrossTheEdge(Actor, false);
	const FVector Ended = Actor->GetActorLocation();
	const FVector Ground =
		Floor->NearestGroundInTheOpen(Ended, CataclysmMovementPlaces::InsideTheEdgeCm(Actor), Began);
	if (!Ground.Equals(Ended, 0.1))
	{
		Actor->SetActorLocation(Ground, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	}
	return bStopped;
}

void UCataclysmMovement::NoteRelocatedInstantly(AActor* Character, const FVector& From)
{
	// WHOEVER EXCHANGES PLACES, TELEPORTS OR BLINKS IS SEEN THERE AT ONCE, also in the middle of a slide.
	FCataclysmBodySlide::End(Character);
	// WHATEVER PUT IT THERE, IT NEVER STAYS PAST AN OPEN EDGE. Nearly every instant move is noted here once it has
	// ended, so a move nobody thought of, and one added later, ends on the nearest ground.
	if (Character && !IsOnGround(Character->GetWorld(), Character->GetActorLocation()))
	{
		Character->SetActorLocation(
			NearestGround(Character->GetWorld(), Character->GetActorLocation(),
						  CataclysmMovementPlaces::InsideTheEdgeCm(Character)),
			/*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	}
	ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Character);
	UCataclysmAbilitySystemComponent* Cataclysm =
		Base ? Cast<UCataclysmAbilitySystemComponent>(Base->GetAbilitySystemComponent()) : nullptr;
	if (Cataclysm)
	{
		Cataclysm->NoteRelocatedInstantly(Base->GetActorLocation() - From);
	}
}

void UCataclysmMovement::SampleStep(ACataclysmCharacterBase* Character)
{
	if (!Character)
	{
		return;
	}

	// AN ABILITY SYSTEM THIS PROJECT DID NOT MAKE KEEPS NO CLOCKS, so there is
	// nowhere to record what this sample saw and nothing reads it either.
	UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<UCataclysmAbilitySystemComponent>(
			Character->GetAbilitySystemComponent());
	if (!Cataclysm)
	{
		return;
	}

	const FVector Now = Character->GetActorLocation();

	// AND THE SAME PLACE FOR ITS TRAVEL SPEED, issue #3039: a second record beside the walk, which a relocation does not
	// shift, so the minion leash sees a blink as ground its commander covered. Before the walk's own reading, so the
	// first sample starts both.
	Cataclysm->NoteTravelSampleAt(Now);

	// AND ITS STEPS, APART FROM THE METRES BELOW, which hold a leap, a charge and a shove as well: Headlong counts what was
	// "moved on foot" (2026-12-22).
	CountStepsHere(Character, /*bStart=*/true);
	Cataclysm->bCarriedAtTheLastSample = UCataclysmMovementSkill::IsCarriedByASkill(Character);
	Cataclysm->bMovedNotOnFootSinceTheLastSample = false;

	if (!Cataclysm->HasSampledLocation())
	{
		// NOTHING TO COMPARE AGAINST YET. Remember where it is and report standing
		// still, which starts the clock so a character that never moves still
		// reads a real number of seconds.
		Cataclysm->NoteSampledAt(Now);
		Cataclysm->NoteDidNotMove();
		return;
	}

	// FLAT DISTANCE, NOT THROUGH THE AIR. A character falling or stepping off a
	// ledge has not walked anywhere, and a row about moving means across the
	// ground.
	const float Metres =
		FVector::Dist2D(Cataclysm->SampledLocation(), Now) / CentimetresPerMetre;

	Cataclysm->NoteSampledAt(Now);

	if (Metres >= MovedMetresThreshold)
	{
		Cataclysm->NoteMovedMetres(Metres, /*bOnFoot=*/false);
	}
	else
	{
		Cataclysm->NoteDidNotMove();
	}
}
