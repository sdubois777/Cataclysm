// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmBurningFloor.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmGroundEffect.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmMadness.h"
// For a sweep's level factor, which multiplies it on a creature only. Issue #2764, slice 2a.
#include "Character/CataclysmEnemyCharacter.h"
#include "Cataclysm.h"
// For the skill that left it, which every sweep's blow carries. Issue #1585.
#include "Abilities/GameplayAbility.h"
// THE FIRST FILE UNDER AbilitySystem/ TO INCLUDE A Dungeon/ HEADER: none of the 12 in
// Dungeon/ was included by any file here before issue #2074. It is here because the record
// of which floor rule last burned whom lives on the floor hazard source, the one owner every
// floor rule's zones share, and a zone asks it before it burns.
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Components/SceneComponent.h"
// For the walking speed of the character a following patch follows. Ruled 2026-10-06.
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "Engine/World.h"
// For walking the level's patches to answer whether a character is standing in
// one of its own. Issue #1162.
#include "EngineUtils.h"
#include "Player/CataclysmPlayerController.h"
#include "TimerManager.h"

ACataclysmGroundZone::ACataclysmGroundZone()
{
	// NOTHING TO DO PER FRAME, FOR ALMOST EVERY PATCH. It finds who is standing
	// in it on a timer a second apart, and ticking would ask sixty times as
	// often for the same answer.
	//
	// SO TICKING IS POSSIBLE AND OFF, RATHER THAN IMPOSSIBLE. A patch that
	// travels, follows its owner or a creature, or draws enemies in needs a
	// per-frame step, and `bCanEverTick = false` cannot be turned on later --
	// it is decided once, here. `TickOnlyWhileNeeded` enables it for a patch
	// that asks for one of the four. Issue #1649.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;

	// See the header. Without a root component the actor has no position and
	// every zone sweeps around the world origin.
	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);
}

ACataclysmGroundZone* ACataclysmGroundZone::Spawn(
	AActor* Owner, const FVector& Location, float RadiusCm, float Duration,
	float DamagePerTick, FName InDamageType)
{
	// A circle is a path whose two ends are the same point.
	return SpawnAlong(Owner, Location, Location, RadiusCm, Duration, DamagePerTick,
					  /*bBurnsEveryone=*/false, InDamageType);
}

ACataclysmGroundZone* ACataclysmGroundZone::SpawnAlong(
	AActor* Owner, const FVector& Start, const FVector& End, float HalfWidthCm,
	float Duration, float DamagePerTick, bool bBurnsEveryone, FName InDamageType,
	FName InDrawnAsType)
{
	if (!IsValid(Owner) || HalfWidthCm <= 0.0f || Duration <= 0.0f)
	{
		return nullptr;
	}

	const FVector Location = Start;
	const float RadiusCm = HalfWidthCm;

	UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// SPAWNED IN TWO STEPS, AND A ONE-STEP SPAWN IS WRONG HERE IN A WAY THAT IS
	// SILENT. Issue #1153. `UWorld::SpawnActor` runs `BeginPlay` before it
	// returns, in any world that has already begun play -- which is every world
	// the game runs in. So every property set on the lines after it was set too
	// late for `BeginPlay` to see, and `BeginPlay` is where the zone asks to be
	// drawn. Every patch of burning ground in the game was drawn with a radius of
	// zero, a far end at the world origin and a duration of nothing. Twenty-two
	// rows leave burning ground, so that was all of them.
	//
	// THE DAMAGE WAS NEVER AFFECTED, WHICH IS WHY IT LASTED. `Sweep` reads the
	// radius, the far end and the damage when its timer fires, long after this
	// function has returned, so standing in a patch always burned for the right
	// amount over the right area. Only the drawing ran at `BeginPlay`.
	//
	// PROVEN ON A DIFFERENT ACTOR FIRST. `ACataclysmTerrain::Spawn` copied this
	// pattern, its wall raised no geometry at all, and switching it to a deferred
	// spawn fixed it. That comment records the same reasoning.
	const FTransform Where(FRotator::ZeroRotator, Location);
	ACataclysmGroundZone* Zone = World->SpawnActorDeferred<ACataclysmGroundZone>(
		ACataclysmGroundZone::StaticClass(), Where, Owner, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Zone)
	{
		return nullptr;
	}

	Zone->RadiusCm = RadiusCm;
	Zone->DamagePerTick = DamagePerTick;
	Zone->bBurnsEveryone = bBurnsEveryone;

	// Read back from the actor rather than trusting Start, so the near end is
	// wherever the actor actually is and the two ends cannot disagree. A deferred
	// spawn has not reached the point where a position would be adjusted, and
	// `AlwaysSpawn` does no adjusting anyway, so this is exact rather than a
	// guard now. It is written this way so this actor and `ACataclysmTerrain`
	// read alike.
	Zone->FarEnd = Zone->GetActorLocation() + (End - Start);

	Zone->SetLifeSpan(Duration);
	// BEFORE FinishSpawning, because `BeginPlay` draws the patch inside it and
	// the type decides the colour of a patch with no `DrawnAsType`.
	Zone->DamageType = InDamageType;
	// AND ITS OWN COLOUR, BEFORE IT TOO, for the reason `SpawnForTheFloor` gives:
	// set after `FinishSpawning`, the first drawing would be the owner's colour.
	// A skill's own ground is given its skill's type here. Issue #818.
	Zone->DrawnAsType = InDrawnAsType;

	// AND NOW IT BEGINS PLAY, with everything above already set. This is the
	// second half of the deferred spawn and the whole reason for it: `BeginPlay`
	// asks to be drawn with the radius, the two ends and the remaining life span.
	Zone->FinishSpawning(Where);

	return Zone;
}

ACataclysmGroundZone* ACataclysmGroundZone::SpawnForTheFloor(
	AActor* Owner, const FVector& Start, const FVector& End, float HalfWidthCm,
	float DamagePerTick, bool bAffectsEveryone, FName InDrawnAsType,
	FName InDamageType)
{
	// NO DURATION TO REFUSE. The other two spawn functions check it because a
	// patch with no stated life would burn for nothing; this one has no stated
	// life by design and ends when the floor does.
	if (!IsValid(Owner) || HalfWidthCm <= 0.0f)
	{
		return nullptr;
	}

	UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// SPAWNED IN TWO STEPS, for the reason SpawnAlong gives at length:
	// UWorld::SpawnActor runs BeginPlay before it returns, and BeginPlay is
	// where a patch asks to be drawn and starts its timers. Everything it
	// reads has to be set before FinishSpawning.
	const FTransform Where(FRotator::ZeroRotator, Start);
	ACataclysmGroundZone* Zone = World->SpawnActorDeferred<ACataclysmGroundZone>(
		ACataclysmGroundZone::StaticClass(), Where, Owner, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Zone)
	{
		return nullptr;
	}

	Zone->RadiusCm = HalfWidthCm;
	Zone->DamagePerTick = DamagePerTick;
	Zone->bBurnsEveryone = bAffectsEveryone;
	Zone->bLastsTheFloor = true;
	Zone->FarEnd = Zone->GetActorLocation() + (End - Start);

	// BEFORE `FinishSpawning`, LIKE EVERY FIELD ABOVE IT, and the comment on the
	// deferred spawn says why: `BeginPlay` is where a patch asks to be drawn, and
	// it runs inside `FinishSpawning`. Set after it, the first drawing would be
	// the owner's colour and only the first redraw seconds later would be right.
	Zone->DrawnAsType = InDrawnAsType;
	// AND ITS DAMAGE TYPE, for the same reason: the first drawing reads it.
	Zone->DamageType = InDamageType;

	// AND NO SetLifeSpan AT ALL, WHICH IS THE WHOLE OF "LASTS THE FLOOR". The
	// floor changing is what ends this one; the declaration says which of two
	// functions destroys it.

	Zone->FinishSpawning(Where);

	return Zone;
}

ACataclysmGroundZone* ACataclysmGroundZone::SpawnWedge(AActor* Owner, const FVector& Apex, const FVector& Facing,
														float LengthCm, float AngleDegrees, float Duration,
														float DamagePerTick)
{
	const FVector Flat(Facing.X, Facing.Y, 0.0);
	UWorld* World = IsValid(Owner) ? Owner->GetWorld() : nullptr;
	if (!World || LengthCm <= 0.0f || AngleDegrees <= 0.0f || Duration <= 0.0f || Flat.IsNearlyZero())
	{
		return nullptr;
	}

	// SPAWNED IN TWO STEPS, as `SpawnAlong` says why, and TURNED TO FACE ITS MIDDLE, which is where the sweep, `Covers`
	// and the drawing read its facing from.
	const FTransform Where(Flat.Rotation(), Apex);
	ACataclysmGroundZone* Zone = World->SpawnActorDeferred<ACataclysmGroundZone>(
		ACataclysmGroundZone::StaticClass(), Where, Owner, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Zone)
	{
		return nullptr;
	}
	Zone->RadiusCm = LengthCm;
	Zone->WedgeDegrees = AngleDegrees;
	Zone->DamagePerTick = DamagePerTick;
	Zone->FarEnd = Zone->GetActorLocation();
	Zone->SetLifeSpan(Duration);
	Zone->FinishSpawning(Where);
	return Zone;
}

ACataclysmGroundZone* ACataclysmGroundZone::SpawnPull(AActor* Owner, const FVector& Where, float RadiusCm, float Seconds,
													  float CmPerSecond, bool bSeen, const FVector& Facing, float Degrees)
{
	const FVector Flat(Facing.X, Facing.Y, 0.0);
	const bool bASlice = Degrees < 360.0f && !Flat.IsNearlyZero();
	UWorld* World = IsValid(Owner) ? Owner->GetWorld() : nullptr;
	if (!World || RadiusCm <= 0.0f || Seconds <= 0.0f || CmPerSecond <= 0.0f || Degrees <= 0.0f)
	{
		return nullptr;
	}

	// IN TWO STEPS, as `SpawnAlong` says why, and turned to face its middle, as `SpawnWedge` is.
	const FTransform Placed(bASlice ? Flat.Rotation() : FRotator::ZeroRotator, Where);
	ACataclysmGroundZone* Zone = World->SpawnActorDeferred<ACataclysmGroundZone>(
		ACataclysmGroundZone::StaticClass(), Placed, Owner, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Zone)
	{
		return nullptr;
	}
	Zone->RadiusCm = RadiusCm;
	Zone->WedgeDegrees = bASlice ? Degrees : 0.0f;
	Zone->FarEnd = Zone->GetActorLocation();
	Zone->bIsNotAPersistentArea = true;
	Zone->bIsDrawn = bSeen;
	Zone->SetLifeSpan(Seconds);
	Zone->FinishSpawning(Placed);
	Zone->PullEnemiesAt(CmPerSecond);
	return Zone;
}

ACataclysmGroundZone* ACataclysmGroundZone::SpawnSeen(AActor* Owner, const FVector& Where, float RadiusCm, float Seconds,
													  FName DrawnAs)
{
	UWorld* World = IsValid(Owner) ? Owner->GetWorld() : nullptr;
	if (!World || RadiusCm <= 0.0f || Seconds <= 0.0f)
	{
		return nullptr;
	}
	// IN TWO STEPS, as `SpawnAlong` says why.
	const FTransform Placed(FRotator::ZeroRotator, Where);
	ACataclysmGroundZone* Zone = World->SpawnActorDeferred<ACataclysmGroundZone>(
		ACataclysmGroundZone::StaticClass(), Placed, Owner, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Zone)
	{
		return nullptr;
	}
	Zone->RadiusCm = RadiusCm;
	Zone->FarEnd = Zone->GetActorLocation();
	Zone->bIsNotAPersistentArea = true;
	Zone->DrawnAsType = DrawnAs;
	Zone->SetLifeSpan(Seconds);
	Zone->FinishSpawning(Placed);
	return Zone;
}

void ACataclysmGroundZone::BeginPlay()
{
	Super::BeginPlay();

	// DRAWN, WHICH UNTIL ISSUE #811 IT WAS NOT. Every patch of burning ground in
	// the game was invisible: this class had a scene component and nothing else,
	// and its own header said so. Eight of the sixteen designed Demonic skills
	// leave one, and a player could stand in any of them and see nothing.
	//
	// HERE RATHER THAN IN Spawn AND SpawnAlong, because both of those end at the
	// same actor and doing it once is one place to get wrong instead of two. It
	// also means a zone placed in a level by hand draws as well as one a skill
	// left.
	//
	// THE COLOUR COMES FROM THE ZONE IF IT WAS GIVEN ONE AND FROM THE OWNER
	// OTHERWISE, and the owner's is NAME_None for a player. A player's SKILL'S
	// OWN GROUND is given one since issue #818: `UCataclysmSkillTemplate::
	// LeaveZoneAlong` hands `SpawnAlong` the skill's type as `DrawnAsType`, so it
	// draws in its skill's colours. Any other zone a player owns and nobody gave
	// a colour or a damage type -- the Time Lock Rift a worn row places -- still
	// draws the system's authored white.
	//
	// THIS SAID "THE COLOUR COMES FROM THE OWNER" UNTIL `DrawnAsType` EXISTED,
	// and that was true of every zone in the game for as long as it was written.
	// `Pestilence_Fungal_Overgrowth` places two kinds of patch that share one
	// owner and have to be told apart, which is what made a per-zone colour
	// necessary. Issues #1820 and #41.
	// A TIMED PATCH IS DRAWN FOR ITS WHOLE LIFE SPAN, EXACTLY AS BEFORE. A
	// floor-lasting one has no life span, so GetLifeSpan() is zero and passing
	// it would draw nothing at all -- the patch would sweep, damage and curse
	// correctly while being invisible, which reads as working and is not.
	const float DrawSeconds = bLastsTheFloor ? FloorDrawSeconds : GetLifeSpan();

	Drawings = AskForTheImpactDrawing(DrawSeconds);

	// AND MARKED ON THE FLOOR IF IT CAN HURT THE PLAYER. See `CanHurtThePlayer`.
	MarkTheHazard();

	if (UWorld* World = GetWorld())
	{
		// First sweep a full tick in rather than at once, so that a zone left by
		// a skill that already hit everyone standing there does not hit them
		// twice in the same instant.
		World->GetTimerManager().SetTimer(
			SweepTimer, this, &ACataclysmGroundZone::Sweep,
			TickSeconds, /*bLoop=*/true, /*InFirstDelay=*/TickSeconds);

		// AND A FLOOR-LASTING PATCH ASKS TO BE DRAWN AGAIN BEFORE THE LAST
		// DRAWING ENDS. One drawing lasts FloorDrawSeconds and this fires every
		// FloorRedrawSeconds, which is shorter, so the two overlap rather than
		// meeting. See the two constants: making them equal leaves a frame with
		// nothing drawn and the patch blinks.
		if (bLastsTheFloor)
		{
			World->GetTimerManager().SetTimer(
				RedrawTimer, this, &ACataclysmGroundZone::Redraw,
				FloorRedrawSeconds, /*bLoop=*/true,
				/*InFirstDelay=*/FloorRedrawSeconds);
		}
	}
}

bool ACataclysmGroundZone::CanHurtThePlayer() const
{
	const AActor* Source = GetOwner();
	if (!IsValid(Source) || !(DamagePerTick > 0.0f))
	{
		return false;
	}
	// THE SAME SPLIT `Sweep` MAKES: a zone that burns everyone reaches the player whoever owns it; any other reaches
	// the owner's enemies, which are the player's side only for an owner on the monsters' side.
	return bBurnsEveryone
		|| UCataclysmTeams::TeamOf(Source) == UCataclysmTeams::IdFor(ECataclysmTeam::Monsters);
}

ACataclysmTelegraphMarker* ACataclysmGroundZone::GetHazardMarker() const
{
	return HazardMarker.Get();
}

void ACataclysmGroundZone::MarkTheHazard()
{
	if (ACataclysmTelegraphMarker* Earlier = HazardMarker.Get())
	{
		Earlier->Dismiss();
	}
	HazardMarker.Reset();
	if (!CanHurtThePlayer())
	{
		BurnTheFloorSoon();
		return;
	}
	// THE TYPE IT IS DRAWN AS, SO THE MARKER AND `NS_Impact_Ground` AGREE; the telegraph's own fill colour for a type
	// with no row, so ground that hurts is never left unmarked for want of a colour.
	FLinearColor Primary;
	FLinearColor Secondary;
	if (!UCataclysmElementVisuals::ColoursFor(TypeItIsDrawnAs(), UCataclysmElementVisuals::IsOfAnEnemy(GetOwner()), Primary, Secondary))
	{
		Primary = FLinearColor::FromSRGBColor(FColor::FromHex(ACataclysmTelegraphMarker::DesignedFillHex));
	}
	HazardMarker = IsWedge()
		? ACataclysmTelegraphMarker::ShowWedgeHazard(this, GetActorLocation(), GetActorForwardVector(), RadiusCm,
													 WedgeDegrees, Primary)
		: ACataclysmTelegraphMarker::ShowGroundHazard(this, GetActorLocation(), FarEnd, RadiusCm, Primary);
	BurnTheFloor();
}

ACataclysmBurningFloor* ACataclysmGroundZone::GetBurningFloor() const
{
	return BurningFloor.Get();
}

void ACataclysmGroundZone::BurnTheFloorSoon()
{
	if (!bBurnsSoon)
	{
		bBurnsSoon = true;
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			bBurnsSoon = false;
			BurnTheFloor();
		}));
	}
}

void ACataclysmGroundZone::BurnTheFloor()
{
	if (const ECataclysmFloorKind Kind = FloorItLies(); Kind != ECataclysmFloorKind::OfItsType)
	{
		LayTheFloor(Kind);
		return;
	}
	if (ACataclysmHurtingFloor* const Lies = HurtingFloor.Get())
	{
		Lies->GoOut();
	}
	HurtingFloor.Reset();
	ACataclysmBurningFloor* const Earlier = BurningFloor.Get();
	const bool bHurtsThePlayer = CanHurtThePlayer();
	// THE PLAYER'S OWN, where the flames are the common ones. Lava, a pillar and the like stay as their skills draw them.
	const FString With = DrawnWith ? FString(DrawnWith) : FString();
	const bool bOwn = !bHurtsThePlayer && bIsDrawn
		&& (With.IsEmpty() || With.EndsWith(TEXT(".NS_Trail_Demonic")) || With.EndsWith(TEXT(".NS_WakeGround_Demonic")));
	const FName Type = TypeItIsDrawnAs();
	if (Type != FName(TEXT("Demonic")) || !(bHurtsThePlayer || bOwn))
	{
		if (Earlier)
		{
			Earlier->GoOut();
		}
		BurningFloor.Reset();
		return;
	}
	FLinearColor Fire;
	FLinearColor Dark;
	UCataclysmElementVisuals::ColoursFor(Type, bHurtsThePlayer, Fire, Dark);
	const FCataclysmBurningShape Shape = ShapeOnTheFloor();
	// ALONG A LINE IT RUNS BEHIND WHOEVER LEFT IT, within a quarter of a second.
	ACataclysmBurningFloor* const Lit = ACataclysmBurningFloor::Light(*this, Shape, Fire, bHurtsThePlayer, LooksUnderIt.IsEmpty(), 0.25f,
															   // LIT ANEW it burns on, unless it had hardly begun to.
															   Earlier && Earlier->GetGameTimeSinceCreation() > 0.3f);
	if (Earlier && Lit)
	{
		Earlier->Destroy();
	}
	if (Lit)
	{
		BurningFloor = Lit;
		if (ACataclysmTelegraphMarker* Marker = HazardMarker.Get())
		{
			Marker->LeaveItToTheFire();
		}
	}
}

FCataclysmBurningShape ACataclysmGroundZone::ShapeOnTheFloor() const
{
	FCataclysmBurningShape Shape;
	Shape.Near = GetActorLocation();
	Shape.Far = FarEnd;
	Shape.RadiusCm = RadiusCm;
	Shape.WedgeDegrees = IsWedge() ? WedgeDegrees : 0.0f;
	Shape.Facing = GetActorForwardVector();
	return Shape;
}

ECataclysmFloorKind ACataclysmGroundZone::FloorItLies() const
{
	const bool bHurtsThePlayer = CanHurtThePlayer();
	// THE PLAYER'S OWN, where no skill draws it in a way of its own. A SKILL WHOSE LOOK STANDS IN IT MAY SAY WHAT THE FLOOR IS UNDER THAT (`LieAs`), and
	// then it lies there though the ground deals no damage: Gravity Well only draws in.
	const bool bNobodySaid = FloorKind == ECataclysmFloorKind::OfItsType;
	if (!bHurtsThePlayer && (DrawnWith || (bNobodySaid && (!bIsDrawn || !(DamagePerTick > 0.0f)))))
	{
		return ECataclysmFloorKind::OfItsType;
	}
	return FloorKind != ECataclysmFloorKind::OfItsType ? FloorKind : ACataclysmHurtingFloor::KindFor(TypeItIsDrawnAs(), bHurtsThePlayer);
}

void ACataclysmGroundZone::LieAs(ECataclysmFloorKind Kind)
{
	FloorKind = Kind;
	BurnTheFloor();
}

ACataclysmHurtingFloor* ACataclysmGroundZone::GetHurtingFloor() const
{
	return HurtingFloor.Get();
}

void ACataclysmGroundZone::LayTheFloor(ECataclysmFloorKind Kind)
{
	ACataclysmHurtingFloor* const Earlier = HurtingFloor.Get();
	const bool bHurtsThePlayer = CanHurtThePlayer();
	FLinearColor Light = FLinearColor::Black;
	FLinearColor Dark;
	UCataclysmElementVisuals::ColoursFor(TypeItIsDrawnAs(), UCataclysmElementVisuals::IsOfAnEnemy(GetOwner()), Light, Dark);
	ACataclysmHurtingFloor* const Lies = ACataclysmHurtingFloor::Lay(*this, ShapeOnTheFloor(), Kind, Light, bHurtsThePlayer,
		// LAID ANEW it lies as it did, unless it had hardly come.
		Earlier && Earlier->GetKind() == Kind && Earlier->GetGameTimeSinceCreation() > 0.3f);
	if (!Lies)
	{
		// NEVER GROUND THAT NOBODY SEES: without its files the player's own has the rings that every other type's has.
		if (!bHurtsThePlayer && !Earlier && Drawings.IsEmpty())
		{
			Drawings = UCataclysmGroundEffect::PlayFor(this, GetActorLocation(), FarEnd, RadiusCm, GetLifeSpan(), TypeItIsDrawnAs(), DrawnWith);
		}
		return;
	}
	if (Earlier)
	{
		Earlier->Destroy();
	}
	HurtingFloor = Lies;
	if (ACataclysmBurningFloor* const Fire = BurningFloor.Get())
	{
		Fire->GoOut();
	}
	BurningFloor.Reset();
	if (ACataclysmTelegraphMarker* const Marker = HazardMarker.Get())
	{
		Marker->LeaveItToTheFire();
	}
}

FName ACataclysmGroundZone::TypeItIsDrawnAs() const
{
	// ITS OWN COLOUR, THEN ITS OWN DAMAGE TYPE, THEN ITS OWNER'S. A patch given
	// neither is drawn exactly as every patch was before `DrawnAsType` existed. A
	// floor patch's type comes before its owner's because that owner, the floor's
	// shared hazard source, has none to give (issue #1924). See `DrawnAsType` for
	// why a patch may want a colour of its own.
	if (!DrawnAsType.IsNone())
	{
		return DrawnAsType;
	}
	return DamageType.IsNone()
		? UCataclysmSkillEffects::DamageTypeOf(GetOwner())
		: DamageType;
}

TArray<TWeakObjectPtr<UNiagaraComponent>> ACataclysmGroundZone::AskForTheImpactDrawing(float Seconds) const
{
	// NOT FOR GROUND THAT CAN HURT THE PLAYER, which the floor marker draws with its own material and smoke. Ruled by
	// the coordinating session on 2026-12-12: `NS_Impact_Ground` stays for the player's own ground and is off for
	// hostile ground, which the marker's look replaces.
	// NOR FOR THE PLAYER'S OWN THAT IS THE FLOOR ITSELF, which needs no rings over it.
	if (CanHurtThePlayer() || !bIsDrawn || FloorItLies() != ECataclysmFloorKind::OfItsType)
	{
		return {};
	}
	return UCataclysmGroundEffect::PlayFor(this, GetActorLocation(), FarEnd, RadiusCm, Seconds, TypeItIsDrawnAs(), DrawnWith);
}

void ACataclysmGroundZone::LeaveUndrawn()
{
	bIsDrawn = false;
	UCataclysmGroundEffect::EndFor(Drawings);
	Drawings.Reset();
	BurnTheFloorSoon();
}

void ACataclysmGroundZone::DrawWith(const TCHAR* SystemPath)
{
	DrawnWith = SystemPath;
	UCataclysmGroundEffect::EndFor(Drawings);
	Drawings = AskForTheImpactDrawing(bLastsTheFloor ? FloorDrawSeconds : GetLifeSpan());
	BurnTheFloorSoon();
}

void ACataclysmGroundZone::ShowAs(TArray<TWeakObjectPtr<UObject>>&& Begun)
{
	if (!Begun.ContainsByPredicate([](const TWeakObjectPtr<UObject>& One) { return One.IsValid(); }))
	{
		return;
	}
	FCataclysmSkillVisuals::EndLasting(ShownAs);
	ShownAs = MoveTemp(Begun);
	bIsDrawn = false;
	UCataclysmGroundEffect::EndFor(Drawings);
	Drawings.Reset();
	BurnTheFloorSoon();
}

void ACataclysmGroundZone::ShowItsFlamesAgain()
{
	if (ShownAs.IsEmpty() || FCataclysmSkillVisuals::IsAnySeen(ShownAs))
	{
		return;
	}
	ShownAs.Reset();
	bIsDrawn = true;
	Drawings = AskForTheImpactDrawing(bLastsTheFloor ? FloorDrawSeconds : GetLifeSpan());
	BurnTheFloorSoon();
}

void ACataclysmGroundZone::Redraw()
{
	// GROUND THAT CAN HURT THE PLAYER IS NOT REDRAWN: its marker lasts as long as it does. See
	// `AskForTheImpactDrawing`.
	if (CanHurtThePlayer())
	{
		return;
	}

	// THE ONES THAT HAVE ALREADY FINISHED ARE DROPPED FIRST. A patch lasting a
	// whole floor redraws every few seconds, and without this the list would
	// grow for as long as the floor lasts while almost every entry in it points
	// at a drawing that ended long ago.
	Drawings.RemoveAll([](const TWeakObjectPtr<UNiagaraComponent>& Weak)
	{
		return !Weak.IsValid();
	});

	Drawings.Append(AskForTheImpactDrawing(FloorDrawSeconds));

	// COUNTED SO A TEST CAN SEE IT. Nothing else about a drawing is observable
	// under the automation run's -nullrhi, so without this a patch that stopped
	// asking would be invisible in play and silent in the suite.
	++RedrawsAsked;
}

void ACataclysmGroundZone::TravelAt(const FVector& CentimetresPerSecond)
{
	TravelPerSecond = CentimetresPerSecond;

	// ONLY A PATCH WITH WORK FOR EVERY FRAME TICKS. Setting this to zero turns
	// it back off, so a patch that stops travelling stops costing a frame. One
	// that follows its owner or a creature, or draws enemies in, goes on
	// ticking for that.
	TickOnlyWhileNeeded();
}

void ACataclysmGroundZone::FollowItsOwnerAt(float PercentOfTheOwnersSpeed)
{
	FollowsItsOwnerAtPercent = FMath::Max(0.0f, PercentOfTheOwnersSpeed);
	TickOnlyWhileNeeded();
}

void ACataclysmGroundZone::FollowTheCreature(AActor* Creature)
{
	FollowsCreature = Creature;
	TickOnlyWhileNeeded();
}

void ACataclysmGroundZone::TickOnlyWhileNeeded()
{
	SetActorTickEnabled(!TravelPerSecond.IsNearlyZero() || FollowsItsOwnerAtPercent > 0.0f
						|| FollowsCreature.IsValid() || EnemyPullPerSecond > 0.0f || AimFollowPerSecond > 0.0f);
}

void ACataclysmGroundZone::FollowTheAimAt(float CentimetresPerSecond, float WithinCm)
{
	AimFollowPerSecond = FMath::Max(0.0f, CentimetresPerSecond);
	AimFollowWithinCm = FMath::Max(0.0f, WithinCm);
	TickOnlyWhileNeeded();
}

void ACataclysmGroundZone::WidenTo(float InRadiusCm)
{
	if (InRadiusCm <= RadiusCm)
	{
		return;
	}
	RadiusCm = InRadiusCm;
	// DRAWN AGAIN AT THE NEW SIZE for what is left of its life, as `TakeOverFrom` draws a merged patch.
	UCataclysmGroundEffect::EndFor(Drawings);
	Drawings = AskForTheImpactDrawing(GetLifeSpan());
	MarkTheHazard();
}

void ACataclysmGroundZone::ShowItClosing(float SecondsBefore, TFunction<TArray<TWeakObjectPtr<UObject>>(const FVector&, float)> Shows)
{
	ShowsItClosing = MoveTemp(Shows);
	ClosingIsSeenBefore = FMath::Max(0.0f, SecondsBefore);
	AskWhetherItCloses();
}

void ACataclysmGroundZone::AskWhetherItCloses()
{
	// ASKED AGAIN WHEN ITS TIME WAS MADE LONGER MEANWHILE.
	constexpr float SoonEnough = 0.02f;
	const float Left = GetLifeSpan();
	if (!ShowsItClosing || bIsSeenToClose || Left <= 0.0f)
	{
		return;
	}
	if (Left > ClosingIsSeenBefore + SoonEnough)
	{
		GetWorldTimerManager().SetTimer(ClosingTimer, this, &ACataclysmGroundZone::AskWhetherItCloses, Left - ClosingIsSeenBefore, /*bLoop=*/false);
		return;
	}
	// KEPT, and asked again should its time be made longer while this is seen (`LastFor`).
	bIsSeenToClose = true;
	SeenClosing = ShowsItClosing(Centre(), Left);
}

void ACataclysmGroundZone::CloseNothingYet()
{
	// WHAT IS MADE OF MODELS SINKS BACK INTO THE FLOOR AS IT IS: ended in the ordinary way a mouth shuts, and it would shut on nobody.
	constexpr double DeepCm = 160.0;
	constexpr float SinksWithinSeconds = 0.25f;
	for (const TWeakObjectPtr<UObject>& One : SeenClosing)
	{
		if (ACataclysmModelLook* const Model = Cast<ACataclysmModelLook>(One.Get()); Model && !Model->IsEnding())
		{
			Model->DrawInTo(Model->GetActorLocation() - FVector(0.0, 0.0, DeepCm), /*AfterSeconds=*/0.0f, SinksWithinSeconds);
			Model->SetLifeSpan(SinksWithinSeconds);
		}
	}
	SeenClosing.RemoveAll([](const TWeakObjectPtr<UObject>& One) { return One.IsValid() && One->IsA<ACataclysmModelLook>(); });
	FCataclysmSkillVisuals::EndLasting(SeenClosing);
	bIsSeenToClose = false;
}

void ACataclysmGroundZone::ClosesNow()
{
	// ENDED BEFORE ITS TIME, it was not seen to close yet. ONCE: what is seen now ends by itself.
	const auto Shows = MoveTemp(ShowsItClosing);
	ShowsItClosing = nullptr;
	if (Shows && !bIsSeenToClose)
	{
		Shows(Centre(), 0.0f);
	}
	// TAKEN OUT BEFORE IT IS CALLED, so what it does cannot make it happen a second time.
	const TFunction<void(const FVector&)> Closing = MoveTemp(AsItEnds);
	AsItEnds = nullptr;
	if (Closing)
	{
		Closing(Centre());
	}
}

TArray<TWeakObjectPtr<ACataclysmGroundZone>> ACataclysmGroundZone::EnemyPullZones;

void ACataclysmGroundZone::PullEnemiesAt(float CentimetresPerSecond)
{
	EnemyPullPerSecond = FMath::Max(0.0f, CentimetresPerSecond);
	EnemyPullZones.RemoveAll([this](const TWeakObjectPtr<ACataclysmGroundZone>& Zone)
	{
		return !Zone.IsValid() || Zone.Get() == this;
	});
	if (EnemyPullPerSecond > 0.0f)
	{
		EnemyPullZones.Add(this);
	}
	TickOnlyWhileNeeded();
}

bool ACataclysmGroundZone::AnotherPullIsNearer(const FVector& Point) const
{
	const double Mine = FVector::DistSquared2D(Point, Centre());
	bool bPastThisOne = false;
	for (const TWeakObjectPtr<ACataclysmGroundZone>& Each : EnemyPullZones)
	{
		const ACataclysmGroundZone* Other = Each.Get();
		if (Other == this)
		{
			bPastThisOne = true;
			continue;
		}
		if (!Other || Other->GetWorld() != GetWorld() || !Other->Covers(Point))
		{
			continue;
		}
		// EQUALLY NEAR, THE EARLIER LAID DRAWS IT, so exactly one of the two does.
		const double Theirs = FVector::DistSquared2D(Point, Other->Centre());
		if (Theirs < Mine || (Theirs == Mine && !bPastThisOne))
		{
			return true;
		}
	}
	return false;
}

TArray<AActor*> ACataclysmGroundZone::EnemiesInside(const AActor& Of) const
{
	return IsWedge()
		? UCataclysmTargeting::FindEnemiesInCone(GetWorld(), &Of, GetActorLocation(), GetActorForwardVector(), RadiusCm,
												 WedgeDegrees)
		: UCataclysmTargeting::FindEnemiesInLine(GetWorld(), &Of, GetActorLocation(), FarEnd, RadiusCm);
}

int32 ACataclysmGroundZone::PullStep(float StepSeconds)
{
	AActor* Source = GetOwner();
	if (StepSeconds <= 0.0f || EnemyPullPerSecond <= 0.0f || !IsValid(Source))
	{
		return 0;
	}

	// THE SEARCH THE SWEEP MAKES, so what this patch slows and what it draws in cannot disagree about who is inside.
	int32 Moved = 0;
	FVector Middle = Centre();
	// "YOUR PULLS PUSH ENEMIES AWAY INSTEAD": Inversion turns this one round too, and drives them out of the patch.
	const bool bAway = UCataclysmEnemyMoves::TurnsPullsRound(Source);
	const TArray<AActor*> Inside = EnemiesInside(*Source);
	// AND HEAVIEST BODY DRAWS THEM TO THE STRONGEST NEAR ITS CENTRE, who stays where it is while it is not alone inside.
	const AActor* const Heaviest = bAway ? nullptr : UCataclysmEnemyMoves::HeaviestNear(Source, Middle);
	if (Heaviest && !(Inside.Num() == 1 && Inside[0] == Heaviest))
	{
		Middle = Heaviest->GetActorLocation();
	}
	for (AActor* Enemy : Inside)
	{
		if (!IsValid(Enemy))
		{
			continue;
		}
		const FVector Stands = Enemy->GetActorLocation();
		bool bAgainstAWallOrAnEnemy = false;
		if (AnotherPullIsNearer(Stands)
			|| !UCataclysmSkillEffects::MoveSteadily(Source, Enemy, Middle, EnemyPullPerSecond * StepSeconds, bAway,
													 bAgainstAWallOrAnEnemy))
		{
			continue;
		}

		// ONE WITHIN A CENTIMETRE OF THE CENTRE WAS NOT MOVED, and is not noted as displaced.
		if (FVector::Dist2D(Stands, Middle) > 1.0)
		{
			// AND A HELD CREATURE'S OWN STEPS ARE MEASURED FROM WHERE IT NOW STANDS, as after every other displacement.
			if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy))
			{
				Creature->NoteDisplaced();
			}
			++Moved;
		}

		// AND THE OWNER MOVED IT, at the centre too, where the draw goes on: "steady pulls included", the Singularity's
		// tree (2026-12-21). Every frame, which pays at most once a second for each enemy.
		UCataclysmSkillEffects::NoteSteadyMove(Source, Enemy, bAway, bAgainstAWallOrAnEnemy);
		if (!bAway)
		{
			// LONG TONGUE OF THE MAW'S TREE (2026-12-22): ground that a skill left and that draws enemies in is that skill pulling.
			UCataclysmMawPrey::NotePulled(Source, Enemy);
		}
	}
	return Moved;
}

float ACataclysmGroundZone::WalkSpeedOf(const AActor* Who)
{
	// ITS ONE CALLER IS `FollowStep`, A ZONE FOLLOWING ITS OWNER, so it keeps pace and reads
	// THE SPEED BEFORE THE SKILL-USE SLOW, the coordinating session's ruling of 2026-12-06, so it does not slow down
	// each time the player swings (`ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCm`).
	return ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCmOf(Who);
}

void ACataclysmGroundZone::FollowStep(float StepSeconds)
{
	// UNDER THE CREATURE IT WAS TOLD TO FOLLOW, wherever that has got to, while it lives (DEM-STF-M-6). ALONG THE GROUND,
	// as below. Once the creature is dead or gone the patch stays where it last was: it is not then drawn to its owner.
	//
	// ASKED WITH `IsExplicitlyNull` AND NOT WITH `Get`, which answers null for a creature already removed from the world as
	// it does for a patch that was never given one. A dead minion's body is removed within the patch's 4 seconds.
	if (!FollowsCreature.IsExplicitlyNull())
	{
		const AActor* Followed = FollowsCreature.Get();
		if (Followed && StepSeconds > 0.0f && !UCataclysmSkillEffects::IsDead(Followed))
		{
			FVector ToIt = Followed->GetActorLocation() - GetActorLocation();
			ToIt.Z = 0.0;
			if (!ToIt.IsNearlyZero())
			{
				MoveBy(ToIt);
			}
		}
		return;
	}

	const AActor* Leader = GetOwner();

	// TOWARD WHERE ITS OWNER AIMS, no further from the owner than the skill reaches. See `FollowTheAimAt`.
	if (StepSeconds > 0.0f && AimFollowPerSecond > 0.0f && IsValid(Leader))
	{
		const APawn* Body = Cast<APawn>(Leader);
		const ACataclysmPlayerController* Player = Body ? Cast<ACataclysmPlayerController>(Body->GetController()) : nullptr;
		FVector Aim;
		if (Player && Player->AimPointUnderCursor(Aim))
		{
			FVector FromTheOwner = Aim - Leader->GetActorLocation();
			FromTheOwner.Z = 0.0;
			FVector ToIt = Leader->GetActorLocation() + FromTheOwner.GetClampedToMaxSize2D(AimFollowWithinCm) - Centre();
			ToIt.Z = 0.0;
			MoveBy(ToIt.GetClampedToMaxSize2D(AimFollowPerSecond * StepSeconds));
			if (!FollowedFrom)
			{
				FollowedFrom = Centre() - ToIt.GetClampedToMaxSize2D(AimFollowPerSecond * StepSeconds);
			}
			if (AsItFollows && FVector::Dist2D(*FollowedFrom, Centre()) >= DrawnEveryCm)
			{
				AsItFollows(*FollowedFrom, Centre());
				FollowedFrom = Centre();
			}
		}
		return;
	}

	if (StepSeconds <= 0.0f || FollowsItsOwnerAtPercent <= 0.0f || !IsValid(Leader))
	{
		return;
	}

	// ALONG THE GROUND, so a patch does not climb to its owner's waist.
	FVector ToOwner = Leader->GetActorLocation() - GetActorLocation();
	ToOwner.Z = 0.0;
	const double Away = ToOwner.Size();

	// NO FURTHER THAN ITS OWNER, which is what "stops on reaching them" is: the step is the smaller of what the
	// speed allows and what is left to cover.
	const double Step = FMath::Min(
		Away, static_cast<double>(WalkSpeedOf(Leader) * FollowsItsOwnerAtPercent / 100.0f * StepSeconds));
	if (Step <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}

	MoveBy(ToOwner / Away * Step);
}

void ACataclysmGroundZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TravelStep(DeltaSeconds);
	FollowStep(DeltaSeconds);
	PullStep(DeltaSeconds);
}

void ACataclysmGroundZone::TravelStep(float StepSeconds)
{
	if (StepSeconds <= 0.0f || TravelPerSecond.IsNearlyZero())
	{
		return;
	}

	MoveBy(TravelPerSecond * StepSeconds);
}

void ACataclysmGroundZone::MoveBy(const FVector& Delta)
{
	// NOT SWEPT AGAINST THE WORLD, AND THAT IS NOT AN OVERSIGHT. This actor's
	// root is a bare `USceneComponent` with no collision shape, so a swept move
	// would test nothing and simply cost more. What stops a patch leaving the
	// floor is whoever decides where to send it, not this.
	AddActorWorldOffset(Delta);

	// THE FAR END IS A WORLD POSITION, SO IT HAS TO BE CARRIED BY HAND. Moving
	// the actor alone would drag the near end away and leave the far end where
	// it was, stretching the shape instead of moving it -- and `IsLong` decides
	// by comparing the two, so a round patch that travelled would start
	// reporting itself as a long one.
	FarEnd += Delta;

	// AND THE VISUAL EFFECTS, WHICH ARE NOT ATTACHED TO THIS ACTOR.
	// `UCataclysmGroundEffect::PlayFor` spawns them at a location rather than
	// parenting them -- its header says so in as many words -- so a patch that
	// moved without this would slide out from under its own fire.
	for (const TWeakObjectPtr<UNiagaraComponent>& Drawing : Drawings)
	{
		if (Drawing.IsValid())
		{
			Drawing->AddWorldOffset(Delta);
		}
	}
	// AND THE FLOOR MARKER, WHICH IS NOT ATTACHED EITHER.
	if (ACataclysmTelegraphMarker* Marker = HazardMarker.Get())
	{
		Marker->AddActorWorldOffset(Delta);
	}
	if (ACataclysmBurningFloor* Fire = BurningFloor.Get())
	{
		Fire->AddActorWorldOffset(Delta);
	}
	if (ACataclysmHurtingFloor* Lies = HurtingFloor.Get())
	{
		Lies->MoveBy(Delta);
	}
	// AND THE FLOOR THAT IS BROKEN OR BURNT UNDER IT: the lava lies where it burns.
	for (const TWeakObjectPtr<ACataclysmGroundLook>& Look : LooksUnderIt)
	{
		if (Look.IsValid())
		{
			Look->MoveBy(Delta);
		}
	}
	for (const TArray<TWeakObjectPtr<UObject>>* const Shown : {&ShownAs, &SeenClosing})
	{
		for (const TWeakObjectPtr<UObject>& One : *Shown)
		{
			if (USceneComponent* const Effect = Cast<USceneComponent>(One.Get()))
			{
				Effect->AddWorldOffset(Delta);
			}
			else if (AActor* const Model = Cast<AActor>(One.Get()))
			{
				Model->AddActorWorldOffset(Delta);
			}
		}
	}

	TravelledCm += Delta.Size();
}

void ACataclysmGroundZone::Sweep()
{
	const TGuardValue<bool> Sweeping(bIsSweeping, true);
	ShowItsFlamesAgain();

	// Named Source rather than Instigator: AActor already has a member of that
	// name, and shadowing it is an error at this project's warning level.
	AActor* Source = GetOwner();

	// WHAT THIS PATCH ACTUALLY DOES TO WHOEVER STANDS IN IT. Either or both.
	const bool bDamages = DamagePerTick > 0.0f;
	const bool bCurses = AppliedEffect.IsValid() && AppliedEffectSeconds > 0.0f;

	// A PATCH THAT DOES NEITHER IS SKIPPED, AND UNTIL ISSUE #1649 THE TEST WAS
	// ONLY ABOUT DAMAGE. A patch carrying a curse and no damage returned here
	// without ever asking who was inside, so it silently did nothing while
	// looking authored -- and `LastSweepCount` reported zero, which reads as
	// "nobody was standing in it" rather than "it never looked".
	//
	// SINGULARITY WELLS IS THE ROW THAT NEEDS THIS: "Pulsing void orbs pull
	// players and projectiles toward them, dealing void damage and slowing
	// movement by 40%." A well authored to slow without damaging would have
	// been the first thing to hit it.
	if (!IsValid(Source) || (!bDamages && !bCurses))
	{
		LastSweepCount = 0;
		return;
	}

	// Asked afresh every sweep. Standing in it is the cost, so who is inside has
	// to be a question about now rather than about when it was created.
	//
	// ONE SEARCH FOR BOTH SHAPES. FindEnemiesInLine with two ends at the same
	// point is a circle of RadiusCm at that point, because IsInLine treats a
	// segment of no length that way, so a round zone and a long one cannot drift
	// apart in behaviour.
	// WHICH SEARCH DEPENDS ON WHOSE FIRE IT IS. Almost every zone belongs to
	// whoever cast it and burns the other side.
	//
	// NO PRODUCTION CODE SETS THIS FLAG, AND THIS COMMENT USED TO SAY OTHERWISE.
	// It read: "The Hellhound's lane burns whatever is standing in it, the
	// Hellhound included, which is the one thing in the design that asks for
	// it." The lane passes `/*bBurnsEveryone=*/false`. Checked one by one on
	// 2026-09-14: the player's skill ground, the Gatekeeper's, the Hellhound's
	// lane, Infernal Rain, Singularity Wells, Grasping Tentacles and Withered
	// Ground all take the default or pass false outright. The only place it is
	// set true is `CataclysmHellhoundTests.cpp`, which writes it on a lane to
	// exercise this branch.
	//
	// SO THE BRANCH IS REAL AND UNUSED, which is a different thing from dead:
	// the test above proves it works, and the first thing in the design to ask
	// for it is the dungeon rule `War_Artillery_Strike`, whose row says "Enemies
	// and players can be hit". THAT RULE DOES NOT SET THIS FLAG EITHER. The
	// circle it places deals no damage, so a flag on it would decide nothing;
	// the rule asks `FindEveryoneInLine` directly when the shell lands. Whether
	// the Hellhound's own lane should burn its own side is a question about the
	// Hellhound and is not answered here.
	//
	// A WEDGE HAS ITS OWN SEARCH, and burns its owner's enemies only: nothing asks for one that burns everyone.
	const TArray<AActor*> Inside = IsWedge()
		? UCataclysmTargeting::FindEnemiesInCone(
			GetWorld(), Source, GetActorLocation(), GetActorForwardVector(), RadiusCm, WedgeDegrees)
		: bBurnsEveryone
		? UCataclysmTargeting::FindEveryoneInLine(
			GetWorld(), Source, GetActorLocation(), FarEnd, RadiusCm)
		: UCataclysmTargeting::FindEnemiesInLine(
			GetWorld(), Source, GetActorLocation(), FarEnd, RadiusCm);

	// A ZONE OF A FLOOR RULE ASKS ITS OWNER BEFORE IT BURNS, so zones of one rule that overlap
	// burn a target once a second between them. Issue #2074. Every other zone has no kind and
	// asks nothing.
	ACataclysmFloorHazardSource* Hazard = BurnsOnceASecondAs.IsNone()
		? nullptr
		: Cast<ACataclysmFloorHazardSource>(Source);
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// ON SO MANY THE CURSE IS SHOWN IN ONE SWEEP, as a blow is on so many of those it strikes.
	int32 CurseShownOn = 0;
	// WHAT A SWEEP DOES TO ONE CHARACTER STANDING IN IT, as a function because the zone's owner may be reached too,
	// below, and by only one half of it: `bDamage` is the damage and `bEffects` is everything else.
	const auto Reach = [&](AActor* Target, bool bDamage, bool bEffects)
	{
		// NOTHING FROM THE GROUND REACHES A CHARACTER NOTHING CAN TOUCH, neither its damage nor what it lays. The owner,
		// 2026-12-21: "Burning ground no longer hurts you during any skill that says 'nothing can touch you'. Today it
		// does, which is a fault." Asked here because a sweep deals its damage by `ApplyDirectDamage`, and it is
		// `UCataclysmSkillEffects::ApplyHit` that asks it for every blow. A burn already on the character goes on.
		if (UCataclysmSkillEffects::IsUntargetable(Target))
		{
			return;
		}

		// AREA AND OVER TIME BOTH. A zone catches whatever is standing in it
		// rather than striking one target, so it cannot be evaded; and it is
		// damage over time, which restarts an energy shield's refill wait. Issue
		// #513. It is not a bleed, so the shield absorbs it (issue #2014).
		// A FLOOR RULE'S PATCH STARTS FROM THE FLOOR RULE'S BLOW, which carries nothing of the character it is dealt in the
		// name of. Issue #3048. Its owner is then the floor's shared hazard source; a zone a character left keeps the
		// ordinary delivery.
		FCataclysmHitDelivery Delivery = Cast<ACataclysmFloorHazardSource>(Source)
			? UCataclysmDungeonModifierEffects::ARulesBlow()
			: FCataclysmHitDelivery();
		Delivery.bIsArea = true;
		Delivery.bIsDamageOverTime = true;
		// AND ITS OWN TYPE WHEN IT HAS ONE, which a floor rule's patch does. The
		// owner passed below is then the floor's shared hazard source, which
		// carries none. Issue #1924.
		Delivery.DamageType = DamageType;
		// AND THE SKILL THAT LEFT IT, when one did, so the hit notice names it and a kill carries its tags to the
		// killer's rows. Issue #1585, ruled 2026-11-01. It only names: `ApplyDirectDamage` reads it for the context.
		Delivery.Skill = SkillThatLeftIt;
		// AND THE ROW EVERY SWEEP CREDITS, captured when the zone was laid, so a sweep credits its skill with what it takes
		// from a creature's health, the skill object there or not. Issue #2764, slice 2a. None for a zone no levelling
		// skill left.
		Delivery.SkillRowToCredit = SkillRowItWasLeftWith;
		// AND, WHEN THAT SKILL HAS GONE, THE TAGS IT LEFT THE ZONE WITH, so the hit and a kill still carry them, with no
		// skill name: the one-use grant `UCataclysmTriggeredSkill::Trigger` makes, removed after the use. Issue #2683,
		// as a projectile whose firing skill has gone does (#2475). Identity only. Null while the skill is there, and
		// for a zone no skill left, whose tags are empty.
		if (!SkillThatLeftIt.IsValid() && !SkillTagsItWasLeftWith.IsEmpty())
		{
			Delivery.SkillTagsWithNoSkill = &SkillTagsItWasLeftWith;
		}
		// WHAT THE SWEEP DID TO THIS TARGET, for the skill's chances rolled below. Nothing when it dealt no damage.
		FCataclysmDamageResult Resolved;
		// ONLY IF THERE IS DAMAGE TO DEAL. A patch that only curses reaches here
		// now, and a hit of zero is still a hit: it would announce itself, count
		// towards anything that reacts to being struck, and read in a combat log
		// as an attack that did nothing.
		// AND A PATCH OF ONE CAST, OF WHICH SEVERAL MAY COVER ONE ENEMY, ASKS ITS CAST. Earthquake's star (WAR-HAM-H-1),
		// K2, accepted 2026-12-10: once a second between them. Every other zone has no record and asks nothing.
		// OR THE WHOLE VOLLEY ITS CAST WAS ONE OF, a gadget's (2026-12-21). See `ItsVolleysSweeps`.
		FCataclysmOneCastsSweeps* const Shared = ItsVolleysSweeps.IsValid() ? ItsVolleysSweeps.Get() : OneCastsSweeps.Get();
		if (bDamage && bDamages && (!Hazard || Hazard->MayBurn(BurnsOnceASecondAs, Target, Now))
			&& (!Shared || Shared->MayDamage(Target, Now)))
		{
			// THE FIRST SWEEP MAY DEAL ITS OWN FIGURE. Issue #1686. `TicksElapsed`
			// is still nought during it, because it moves after the sweep.
			// AND MORE FOR EACH ENEMY THIS SWEEP FOUND INSIDE, when a row says so. Ruled 2026-10-06.
			// AND THE LEAVING SKILL'S LEVEL ON A CREATURE, read once at laying (`LevelFactorOnCreatures`). Issue #2764,
			// slice 2a (F2).
			const float ThisSweep = (TicksElapsed == 0 && FirstSweepDamage >= 0.0f
				? FirstSweepDamage
				: DamagePerTick)
				* (1.0f + FMath::Max(0.0f, MorePerEnemyInsidePercent) * Inside.Num() / 100.0f)
				* (Cast<ACataclysmEnemyCharacter>(Target) ? LevelFactorOnCreatures : 1.0f);
			UCataclysmSkillEffects::ApplyDirectDamage(Source, Target,
													  ThisSweep, Delivery, &Resolved);
		}

		// WHAT THE ZONE LAYS FROM HERE ON IS SAID TO BE A ZONE'S. Ruled 2026-10-13: a zone's debuff counts as its
		// owner's, for a row that cuts what a debuffed enemy deals, only while the owner holds Conduit, and every
		// call below names the owner as instigator. AFTER THE DAMAGE, so a debuff a row of the owner's lays when
		// that blow lands is still the owner's own. See `UCataclysmDebuffs::NoteLaid`.
		const FCataclysmZoneLaying LaidByAZone;
		// AND THE SKILL THAT LEFT THE ZONE MADDENS WHOM IT MADDENS.
		const FCataclysmMadnessCause Because(SkillRowItWasLeftWith);

		// AND THE CURSE, IF THIS ZONE CARRIES ONE. The Wand's Foul Wake: "the
		// ground you fled ... strips the Demonic resistance of anything that
		// walks into it". Laid on every sweep, which refreshes rather than
		// stacks, so the curse runs its own duration from the moment the target
		// last stood here.
		if (bEffects && bCurses)
		{
			UCataclysmSkillEffects::ApplyNamedEffect(
				Source, Target, AppliedEffect, AppliedEffectSeconds,
				AppliedEffectMagnitude, AppliedEffectDamageType);
			if (bShowsItsCurse && !InsideLastSweep.Contains(Target) && CurseShownOn < CataclysmSkillVisualRows::StruckAtOnce)
			{
				++CurseShownOn;
				FCataclysmSkillVisuals::BeginWound(*Source, *Target, SkillRowItWasLeftWith, AppliedEffectDamageType, Target->GetActorLocation(),
												   MakeArrayView(&AppliedEffect, 1), ECataclysmVisualMoment::Cursed, 0.0f, AppliedEffectSeconds);
			}
		}

		// AND A SLOW, IF A ROW GIVES THIS ZONE ONE. Ruled 2026-10-06. Beside the curse and not in its place: a zone
		// carries one curse, and this is a second effect.
		//
		// STATED WITH ITS SIZE, through the call `UCataclysmAilments::Apply` itself uses for a cripple. The first
		// version of this called `ApplyNamedEffect`, which for an effect whose row moves no attribute lays the tag
		// alone and drops the size; every zone slow was then the Cripple row's own 30%, whatever the stat said.
		// That call does not hold the size to the row's cap, so it is held here.
		if (bEffects && SlowsThoseInsidePercent > 0.0f)
		{
			const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
			const float Cap = UCataclysmSkillEffects::NumbersForEffectTag(Cripple).StrengthCap;
			UCataclysmSkillEffects::ApplyTagForDuration(
				Source, Target, Cripple, SlowSeconds,
				Cap > 0.0f ? FMath::Min(SlowsThoseInsidePercent, Cap) : SlowsThoseInsidePercent);
		}

		// AND A STAGGER FOR WHOEVER WAS NOT INSIDE AT THE SWEEP BEFORE. Ruled 2026-10-06.
		if (bEffects && bStaggersThoseEntering && !InsideLastSweep.Contains(Target))
		{
			UCataclysmSkillEffects::ApplyStagger(Source, Target);
		}

		// AND THE CHANCES OF THE SKILL THAT LEFT IT, rolled on an enemy this sweep damaged, as a blow rolls the chances it
		// carries: only when the sweep dealt something, its shield's part counted, and a bleed only when it reached
		// health (`RollChancesOn`). Issue #3098, Part 4(a). NOT ON ITS OWNER, whom a row's sweep may also reach: these
		// are the owner's ailments, laid on their enemies.
		//
		// NOT THE ONE THE ZONE ITSELF LAYS BELOW, whose chance goes into that one's strength, as a blow's does.
		const FCataclysmAilmentKind* const Own =
			bEffects && !OwnAilment.IsNone() ? UCataclysmAilments::KindNamed(OwnAilment.ToString()) : nullptr;
		float OwnersChance = 0.0f;
		if (bEffects && !ChancesItCarries.IsEmpty() && Target != Source)
		{
			TMap<FName, float> Chances = ChancesItCarries;
			UCataclysmAilments::AddWhatTheTargetGives(UCataclysmTargeting::AbilitySystemOf(Source), SkillTagsItWasLeftWith,
													  Target, Chances);
			if (Own)
			{
				Chances.RemoveAndCopyValue(FName(Own->DataName), OwnersChance);
			}
			if (UCataclysmAilments::BlowCanCarryAnAilment(Target, Resolved.Landed()))
			{
				UCataclysmAilments::RollChancesOn(Chances, Source, Target, Resolved.DealtToHealth,
												  /*bIsBlunt=*/false, Resolved.bWasCritical, SkillThatLeftIt.Get());
			}
		}

		// AND THE AILMENT OF THE ZONE'S OWN DAMAGE TYPE, certain, AT THE STRENGTH THE OWNER'S OWN CHANCE GIVES IT
		// (`UCataclysmAilments::LayStated`), and at its ordinary figures on its owner. Ruled 2026-10-06.
		//
		// AND THE TAGS OF THE SKILL THAT LEFT THE ZONE, AND NO SKILL, so a kill by the ailment's ticks carries them.
		// Issue #2683, ruled by the coordinating session 2026-11-01 (J2): a zone's own ailment carries tags only, no
		// skill name. Identity only (J1): the ailment is priced as it was, with no skill. Null for a zone no skill
		// left, whose tags are empty.
		if (Own)
		{
			FCataclysmStatedAilment Stated;
			Stated.OwnChancePercent = OwnersChance;
			Stated.bOfABlow = false;
			Stated.SkillTagsWithNoSkill = SkillTagsItWasLeftWith.IsEmpty() ? nullptr : &SkillTagsItWasLeftWith;
			Stated.SkillRowWithNoSkill = SkillRowItWasLeftWith;
			UCataclysmAilments::LayStated(Source, Target, *Own, Stated);
		}
	};

	// "EACH OF YOUR SKILLS HITS AT MOST ONE ENEMY PER USE" (D1-1): EACH PULSE IS A USE OF ITS OWN AND REACHES ONLY THE
	// ENEMY NEAREST THE ZONE, ruled by the coordinating session on 2026-12-18 as aura pulses were (Q4), so what a use
	// leaves behind is not an exception a player finds by testing. Asked with the tags of the skill that left it. What
	// is not an enemy -- an ally in a zone that reaches everyone -- is reached as before. Every enemy inside still
	// counts for "more damage for each enemy inside" and for `LastSweepCount`: the row limits what is struck.
	TArray<AActor*> Reached = Inside;
	{
		const UCataclysmSkillTemplate* LeftBy = Cast<const UCataclysmSkillTemplate>(SkillThatLeftIt.Get());
		if (UCataclysmAbilitySystemComponent::StrikesOneEnemyAtATime(
				Source, LeftBy ? LeftBy->SkillTags : SkillTagsItWasLeftWith))
		{
			AActor* Nearest = UCataclysmAbilitySystemComponent::NearestEnemyOf(Inside, GetActorLocation(), Source);
			Reached.RemoveAll([Nearest, Source](const AActor* One)
			{
				return One != Nearest && UCataclysmTargeting::IsHostileTo(One, Source);
			});
		}
	}
	for (AActor* Target : Reached)
	{
		Reach(Target, /*bDamage=*/true, /*bEffects=*/true);
	}

	// AND THE CHARACTER WHO LEFT IT, WHERE A ROW SAYS SO AND THEY STAND IN IT. The owner decided on 2026-10-06 that
	// a character's own zones may hurt them where a row's sentence says so. Two rows and two flags: one for the
	// damage, one for the effects.
	//
	// AFTER THE ENEMIES AND NOT AMONG THEM, so the owner is not counted by "increased damage for each enemy
	// standing in them" and not by `LastSweepCount`. NOT TWICE: a zone that reaches everyone has found its owner
	// already.
	const bool bOwnerIsReached = (bAlsoDamagesItsOwner || bAlsoLaysItsEffectsOnItsOwner)
		&& !Inside.Contains(Source)
		&& !UCataclysmSkillEffects::IsDead(Source)
		&& Covers(Source->GetActorLocation());
	if (bOwnerIsReached)
	{
		Reach(Source, bAlsoDamagesItsOwner, bAlsoLaysItsEffectsOnItsOwner);
	}

	// WHO WAS INSIDE, FOR THE NEXT SWEEP TO TELL WHO HAS ENTERED. The owner too, where it was reached, so it is
	// staggered when it enters and not again while it stays.
	InsideLastSweep.Reset();
	for (AActor* Target : Inside)
	{
		InsideLastSweep.Add(Target);
	}
	if (bOwnerIsReached)
	{
		InsideLastSweep.Add(Source);
	}

	LastSweepCount = Inside.Num();
	++TicksElapsed;
}

void ACataclysmGroundZone::LifeSpanExpired()
{
	// RECORDED BEFORE THE BASE DESTROYS THIS, because the base call is what
	// reaches EndPlay, and EndPlay is where the flag is read.
	bExpiredNaturally = true;

	// AND IT CLOSES, for ground a row gives an end of its own.
	ClosesNow();

	Super::LifeSpanExpired();
}

TArray<TWeakObjectPtr<ACataclysmGroundZone>> ACataclysmGroundZone::PullZones;

void ACataclysmGroundZone::SetProjectilePull(float DegreesPerSecond)
{
	ProjectilePullDegrees = FMath::Max(0.0f, DegreesPerSecond);
	PullZones.RemoveAll([this](const TWeakObjectPtr<ACataclysmGroundZone>& Zone)
	{
		return !Zone.IsValid() || Zone.Get() == this;
	});
	if (ProjectilePullDegrees > 0.0f)
	{
		PullZones.Add(this);
	}
}

void ACataclysmGroundZone::EndPlay(const EEndPlayReason::Type Reason)
{
	// OUT OF BOTH PULL REGISTERS, and any entry already gone with it, so neither grows past what stands.
	const auto GoneOrThis = [this](const TWeakObjectPtr<ACataclysmGroundZone>& Zone)
	{
		return !Zone.IsValid() || Zone.Get() == this;
	};
	PullZones.RemoveAll(GoneOrThis);
	EnemyPullZones.RemoveAll(GoneOrThis);

	// A PATCH THAT FINISHED ITS OWN LIFE LEAVES ITS DRAWINGS ALONE, which is
	// the whole of the recorded decision to spawn them detached: the fire burns
	// out rather than vanishing at the instant the actor goes.
	//
	// ANYTHING ELSE ENDS THEM. See the header: this is "expired, or anything
	// else", not "floor change or expiry". A patch cut short leaves fire
	// burning where it used to be, and on a floor change that is a place with
	// nothing in it, because everything else on that floor went in the same
	// instant. Issue #1660.
	if (!bExpiredNaturally)
	{
		UCataclysmGroundEffect::EndFor(Drawings);
	}
	// WHAT IT WAS SHOWN AS HAS NO TIME OF ITS OWN, so it ends here either way, and fades.
	FCataclysmSkillVisuals::EndLasting(ShownAs);

	Drawings.Reset();

	// THE FLOOR MARKER GOES HOWEVER THE ZONE ENDS: it has no life span of its own.
	if (ACataclysmTelegraphMarker* Marker = HazardMarker.Get())
	{
		Marker->Dismiss();
	}
	HazardMarker.Reset();

	// THE FIRE BURNS DOWN where the ground's time was over, and is gone at once where the ground was cut short.
	if (ACataclysmBurningFloor* Fire = BurningFloor.Get())
	{
		if (bExpiredNaturally)
		{
			Fire->GoOut();
		}
		else
		{
			Fire->Destroy();
		}
	}
	BurningFloor.Reset();
	if (ACataclysmHurtingFloor* Lies = HurtingFloor.Get())
	{
		// A HEADSTONE'S GRAVE IS CUT SHORT WHEN THE STONE BREAKS, and that is when the earth closes over it.
		if (bExpiredNaturally || Lies->GetKind() == ECataclysmFloorKind::Grave)
		{
			Lies->GoOut();
		}
		else
		{
			Lies->Destroy();
		}
	}
	HurtingFloor.Reset();

	Super::EndPlay(Reason);
}

void ACataclysmGroundZone::AlsoApply(FGameplayTag EffectTag, float Seconds,
									 float Magnitude, FName InDamageType)
{
	AppliedEffect = EffectTag;
	AppliedEffectSeconds = Seconds;
	AppliedEffectMagnitude = Magnitude;
	AppliedEffectDamageType = InDamageType;
}

void ACataclysmGroundZone::AlsoHealItsOwner(float Scale)
{
	// A SCALE OF ONE OR LESS IS NOT RECORDED, so `RegenerationScaleFor` can skip
	// a zone by reading one field. Every patch in the game but Blood Pyre's is
	// in that state and never asks the geometry question below.
	OwnersRegenerationScale = FMath::Max(1.0f, Scale);
}

void ACataclysmGroundZone::BelongToTheFloor()
{
	SetOwner(ACataclysmFloorHazardSource::ForFloor(GetWorld()));
}

bool ACataclysmGroundZone::Covers(const FVector& Point) const
{
	// THE SAME TEST THE SWEEP MAKES, and deliberately the same one:
	// `FindEnemiesInLine` and `FindEveryoneInLine` both decide who is inside
	// with `IsInLine`, and a segment of no length is a circle at that point. So
	// a round patch and a long one cannot disagree about their own extent, and
	// what heals the owner covers exactly the ground that burns everybody else.
	if (IsWedge())
	{
		return UCataclysmTargeting::IsInCone(GetActorLocation(), GetActorForwardVector(), Point, RadiusCm, WedgeDegrees);
	}
	return UCataclysmTargeting::IsInLine(GetActorLocation(), FarEnd, Point,
										 RadiusCm);
}

float ACataclysmGroundZone::RegenerationScaleFor(const AActor* Who)
{
	if (!IsValid(Who))
	{
		return 1.0f;
	}

	UWorld* World = Who->GetWorld();
	if (!World)
	{
		return 1.0f;
	}

	float Scale = 1.0f;
	for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
	{
		const ACataclysmGroundZone* Zone = *It;

		// ITS OWN, WHICH IS THE WHOLE OF "YOUR OWN PYRE". A patch somebody else
		// left heals nobody, including whoever is standing in it.
		//
		// THE SCALE IS READ BEFORE THE GEOMETRY, so every other patch in the
		// level costs one float comparison rather than a containment test.
		if (!IsValid(Zone) || Zone->OwnersRegenerationScale <= 1.0f
			|| Zone->GetOwner() != Who)
		{
			continue;
		}

		if (Zone->Covers(Who->GetActorLocation()))
		{
			// THE LARGEST RATHER THAN THE PRODUCT. See the header: two patches
			// that each promise "doubles" do not promise a quadrupling.
			Scale = FMath::Max(Scale, Zone->OwnersRegenerationScale);
		}
	}

	return Scale;
}

void ACataclysmGroundZone::LastFor(float Seconds)
{
	if (Seconds <= 0.0f || bLastsTheFloor)
	{
		return;
	}
	// THE LIFE SPAN FROM NOW, which `AActor::SetLifeSpan` restarts, and the drawings ended and asked for again at the
	// new length, as `BeginPlay` asks for them at a timed patch's whole life span.
	SetLifeSpan(Seconds);
	UCataclysmGroundEffect::EndFor(Drawings);
	Drawings = AskForTheImpactDrawing(Seconds);
	// WHAT WAS SEEN OF ITS END ALREADY GOES, and is seen again before the end it has now: a mouth shut on nobody, and the blow fell without one.
	CloseNothingYet();
	AskWhetherItCloses();
}

float ACataclysmGroundZone::RadiusScaleAfterMerges(int32 Merges)
{
	const float AreaAdded = FMath::Min(static_cast<float>(FMath::Max(0, Merges)) * AreaAddedPerMerge,
									   MostAreaAddedByMerging);
	return FMath::Sqrt(1.0f + AreaAdded);
}

bool ACataclysmGroundZone::BurnIsDue(double& LastSeconds, double NowSeconds)
{
	const double Late = NowSeconds - (LastSeconds + TickSeconds);
	if (Late < -BurnSlackSeconds)
	{
		return false;
	}
	LastSeconds = Late < BurnSlackSeconds ? LastSeconds + TickSeconds : NowSeconds;
	return true;
}

bool FCataclysmOneCastsSweeps::MayDamage(const AActor* Target, double NowSeconds)
{
	if (!Target)
	{
		return true;
	}
	const TWeakObjectPtr<const AActor> Key(Target);
	if (double* Last = LastDamagedAt.Find(Key))
	{
		return ACataclysmGroundZone::BurnIsDue(*Last, NowSeconds);
	}
	LastDamagedAt.Add(Key, NowSeconds);
	return true;
}

ACataclysmGroundZone* ACataclysmGroundZone::LiveZoneToMergeInto(const AActor* Owner, FName Key, const FVector& Start,
																 const FVector& End, const FCataclysmOneCastsSweeps* NotOfCast)
{
	// ENEMY GROUND IS UNTOUCHED, ruled 2026-12-06: a creature casting a player's skill still stacks as before. An owner
	// with no side at all -- a test's caster -- merges, as a player's ground does.
	if (!IsValid(Owner) || Key.IsNone()
		|| UCataclysmTeams::TeamOf(Owner) == UCataclysmTeams::IdFor(ECataclysmTeam::Monsters))
	{
		return nullptr;
	}
	UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// THE SAME TEST `IsLong` MAKES, so a new patch and a live one agree on which shape each is.
	const bool bNewIsLong = !End.Equals(Start);
	const FVector NewCentre = (Start + End) * 0.5f;
	ACataclysmGroundZone* Nearest = nullptr;
	float NearestSquared = TNumericLimits<float>::Max();
	for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
	{
		ACataclysmGroundZone* Zone = *It;
		// A DESTROYED PATCH IS SKIPPED, which is what makes "only one persistent AOE" end the earlier patch rather
		// than feed it: that rule destroys it before the new one is laid.
		if (!IsValid(Zone) || Zone->GetOwner() != Owner || Zone->MergesAs != Key || Zone->bLastsTheFloor
			|| Zone->bIsNotAPersistentArea || Zone->IsLong() != bNewIsLong || !Zone->Covers(NewCentre)
			// NOR A PATCH OF THE CAST BEING LAID. Earthquake's star (WAR-HAM-H-1), K3, accepted 2026-12-10.
			|| (NotOfCast && Zone->OneCastsSweeps.Get() == NotOfCast))
		{
			continue;
		}
		const float Squared = FVector::DistSquared(NewCentre, (Zone->GetActorLocation() + Zone->FarEnd) * 0.5f);
		if (Squared < NearestSquared)
		{
			NearestSquared = Squared;
			Nearest = Zone;
		}
	}
	return Nearest;
}

void ACataclysmGroundZone::TakeOverFrom(ACataclysmGroundZone* Earlier)
{
	if (!IsValid(Earlier) || Earlier == this)
	{
		return;
	}

	// GROWN FROM THIS PATCH'S OWN RADIUS, THE NEWEST CAST'S, so a change to the owner's area of effect between casts
	// takes effect, and capped by the count rather than compounded on the earlier patch's grown radius.
	MergesTaken = Earlier->MergesTaken + 1;
	RadiusCm *= RadiusScaleAfterMerges(MergesTaken);

	KeepTheSweepsOf(Earlier);

	// DRAWN AGAIN AT THE GROWN SIZE for what is left of its life, which a patch laid this instant has whole.
	UCataclysmGroundEffect::EndFor(Drawings);
	Drawings = AskForTheImpactDrawing(GetLifeSpan());
	MarkTheHazard();

	// AND THE EARLIER PATCH GOES, which ends its drawing: it was cut short rather than expiring (`EndPlay`). IT CLOSES ON NOBODY (`AsItEnds`), so what was seen
	// of that goes with it, and this patch has an end of its own.
	Earlier->CloseNothingYet();
	Earlier->Destroy();
}

void ACataclysmGroundZone::KeepTheSweepsOf(ACataclysmGroundZone* Earlier)
{
	if (!IsValid(Earlier) || Earlier == this)
	{
		return;
	}

	// WHO STOOD IN IT, so an enemy already inside is not staggered again for "entering" the merged patch; and HOW MANY
	// SWEEPS IT MADE, so the first sweep's own figure (issue #1686) is dealt once per patch and not once per cast.
	InsideLastSweep = Earlier->InsideLastSweep;
	TicksElapsed = Earlier->TicksElapsed;

	// AND ITS SWEEP TIMING. This patch's own timer would first sweep a full tick from now, so casts made less than a
	// second apart would put the sweep off for as long as they continued. The earlier patch's next sweep is kept, and
	// every sweep after it is a tick apart: one sweep a second under merged casts, as under one.
	if (UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		// ONE THAT IS DUE IN THIS VERY FRAME IS MADE IN THE NEXT, and not lost. Its timer answers nought or less then, and until
		// 2026-12-23 this patch waited a whole tick instead: a gadget whose steps fell on the sweeps never swept at all.
		// NOT WHEN THE EARLIER PATCH IS SWEEPING NOW: that sweep is being made, and the next is a tick away.
		if (Timers.TimerExists(Earlier->SweepTimer) && !Earlier->bIsSweeping)
		{
			Timers.SetTimer(SweepTimer, this, &ACataclysmGroundZone::Sweep, TickSeconds, /*bLoop=*/true,
							/*InFirstDelay=*/FMath::Max(Timers.GetTimerRemaining(Earlier->SweepTimer), UE_KINDA_SMALL_NUMBER));
		}
		Timers.ClearTimer(Earlier->SweepTimer);
	}
}
