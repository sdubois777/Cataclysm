// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWatcherCharacter.h"

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmDroppedEyeCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* ACataclysmWatcherCharacter::WatcherName = TEXT("The Watcher");

// A LOOK AND NO BLOW OF ITS ARMS: an area no step aside evades, and ranged, as the Void Nexus's Devour.
const TCHAR* ACataclysmWatcherCharacter::StareTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

namespace
{
	/** The way over the floor from one place to another, or `Otherwise` when they are one place. */
	FVector WatcherWayTo(const FVector& From, const FVector& To, const FVector& Otherwise)
	{
		return FVector(To.X - From.X, To.Y - From.Y, 0.0).GetSafeNormal(1.0, Otherwise.GetSafeNormal2D());
	}

	/** A circle strikes at the height of a body's middle: along the floor itself it would fall short of what is marked. */
	const FVector WatcherStruckFrom(0.0, 0.0, 90.0);

	/** Beyond this the fight has left it, and the camera comes back. */
	constexpr double WatcherFightReachesCm = 2500.0;
}

ACataclysmWatcherCharacter::ACataclysmWatcherCharacter()
{
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Watcher();
	PhaseHealthFractions = {ThreeEyesHealthFraction};
	MeleeReachCm = WalksUpToCm;
	GetCapsuleComponent()->InitCapsuleSize(Body.CapsuleRadiusCm, Body.CapsuleHalfHeightCm);
	SetHitReactionClipsIn(Body.AnimationFolder, Body.Struck[0], Body.Struck[1], Body.Struck[2], Body.Struck[3]);
	GetCharacterMovement()->RotationRate = FRotator(0.0f, TurnsDegreesPerSecond, 0.0f);
}

float ACataclysmWatcherCharacter::DesignedSecondsBetweenAttacks() const
{
	const float WithOneEye = Super::DesignedSecondsBetweenAttacks();
	return HasThreeEyes() ? FMath::Min(WithOneEye, ThreeEyesSecondsBetweenAttacks) : WithOneEye;
}

TArray<FVector> ACataclysmWatcherCharacter::WaysItLooks(const FVector& Facing, bool bThreeEyes)
{
	const FVector Ahead = Facing.GetSafeNormal2D();
	if (!bThreeEyes)
	{
		return {Ahead};
	}
	return {Ahead, Ahead.RotateAngleAxis(120.0, FVector::UpVector), Ahead.RotateAngleAxis(240.0, FVector::UpVector)};
}

bool ACataclysmWatcherCharacter::AnEyeSees(const FVector& Where) const
{
	const FVector Way = WatcherWayTo(GetActorLocation(), Where, GetActorForwardVector());
	const double Within = FMath::Cos(FMath::DegreesToRadians(StareAngleDegrees * 0.5));
	return WaysItLooks(GetActorForwardVector(), HasThreeEyes())
		.ContainsByPredicate([&](const FVector& Look) { return FVector::DotProduct(Look, Way) >= Within; });
}

TArray<FCataclysmEnemyAbility> ACataclysmWatcherCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Snap;
	Snap.Name = TEXT("Snap");
	Snap.MaxRangeCm = SnapRadiusCm;
	Snap.CooldownSeconds = SnapCooldownSeconds;
	Snap.WindUpSeconds = SnapWarningSeconds;
	Snap.DamagePercent = SnapDamagePercent;
	Snap.Shape = ECataclysmSkillShape::Strike;
	Snap.MarkerRadiusCm = SnapRadiusCm;

	// NOT ONE THAT WAITS UNTIL IT FACES ITS TARGET, as a shot does: its brain does nothing else while it turns, so somebody
	// running round it would stop all its attacks. It is held back instead until an eye sees its target.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	FCataclysmEnemyAbility Stare;
	Stare.Name = TEXT("Stare");
	Stare.Phase = !Target || AnEyeSees(Target->GetActorLocation()) ? 1 : PhaseNeverReached;
	Stare.MaxRangeCm = StareReachCm;
	Stare.CooldownSeconds = StareCooldownSeconds;
	Stare.WindUpSeconds = StareWarningSeconds;
	Stare.DamagePercent = StareDamagePercent;
	Stare.Shape = ECataclysmSkillShape::Strike;
	Stare.MarkerRadiusCm = StareReachCm;
	Stare.ConeAngleDegrees = StareAngleDegrees;
	// IT DRAWS ITS OWN, one wedge for each eye.
	Stare.bDrawsNoMarker = true;

	FCataclysmEnemyAbility Stamp;
	Stamp.Name = TEXT("Stamp");
	Stamp.MaxRangeCm = StampReachCm;
	Stamp.WindUpSeconds = StampWarningSeconds;
	Stamp.DamagePercent = StampDamagePercent;
	Stamp.Shape = ECataclysmSkillShape::Strike;
	Stamp.MarkerRadiusCm = StampRadiusCm;
	// AND THIS ONE, because its brain draws a strike's circle round the one who strikes.
	Stamp.bDrawsNoMarker = true;
	Stamp.bIsBasicAttack = true;

	return {Snap, Stare, Stamp};
}

void ACataclysmWatcherCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	DismissItsMarkers();
	PendingWindUpAbility = INDEX_NONE;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	WindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
	PendingWindUpAbility = Index;

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const FVector AimedAt = Brain && Brain->WindingUpAbility == Index
		? Brain->WindUpAimedAt
		: ACataclysmEnemyController::FloorUnder(this, (Target ? Target : this)->GetActorLocation());
	// EACH OUTLASTS THE BLOW BY A THOUGHT, as its brain's own do; the blow takes it away.
	constexpr float Beyond = ACataclysmEnemyController::ThinkIntervalSeconds;
	if (Index == StareAbility)
	{
		// FROM WHERE IT AIMED, so the wedge lies on whom it sees and the others a third of a circle from it.
		StareFrom = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
		StareWays = WaysItLooks(WatcherWayTo(StareFrom, AimedAt, GetActorForwardVector()), HasThreeEyes());
		for (const FVector& Way : StareWays)
		{
			AttackMarkers.Add(ACataclysmTelegraphMarker::ShowCone(this, StareFrom, Way, StareReachCm, StareAngleDegrees,
																  StareWarningSeconds + Beyond));
		}
	}
	else if (Index == StampAbility)
	{
		AttackMarkers.Add(
			ACataclysmTelegraphMarker::ShowCircle(this, AimedAt, StampRadiusCm, StampWarningSeconds + Beyond));
	}
}

void ACataclysmWatcherCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	UWorld* World = GetWorld();
	DismissItsMarkers();
	PendingWindUpAbility = INDEX_NONE;
	if (!World)
	{
		return;
	}
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	if (Index == SnapAbility)
	{
		StrikeThese(UCataclysmTargeting::FindEnemiesInSphere(World, this, Feet + WatcherStruckFrom, SnapRadiusCm), SnapDamagePercent,
					SoulHarvestTags, TEXT("Snap"));
	}
	else if (Index == StareAbility)
	{
		if (StareWays.IsEmpty())
		{
			// BEGUN WITH NO WARNING OF ITS OWN: an echo of the past makes its one attack so.
			StareFrom = Feet;
			StareWays = WaysItLooks(WatcherWayTo(Feet, AimedAt, GetActorForwardVector()), HasThreeEyes());
		}
		TArray<AActor*> Caught;
		for (const FVector& Way : StareWays)
		{
			// ONCE EACH: where the wedges begin, inside its body, one stands in more than one of them.
			for (AActor* One : UCataclysmTargeting::FindEnemiesInCone(World, this, StareFrom, Way, StareReachCm,
																	  StareAngleDegrees))
			{
				Caught.AddUnique(One);
			}
		}
		StareWays.Reset();
		StrikeThese(Caught, StareDamagePercent, StareTags, TEXT("Stare"));
	}
	else if (Index == StampAbility)
	{
		StrikeThese(UCataclysmTargeting::FindEnemiesInSphere(World, this, AimedAt + WatcherStruckFrom, StampRadiusCm), StampDamagePercent,
					CleaveTags, TEXT("Stamp"));
	}
}

void ACataclysmWatcherCharacter::Tick(float DeltaSeconds)
{
	// BEFORE THE LOOP IS CHOSEN, which takes whatever its idle is.
	IdleAnimation = bAsleepForTheFloorRule && AsleepIdle ? AsleepIdle : AwakeIdle;
	Super::Tick(DeltaSeconds);
	if (UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!AttackMarkers.IsEmpty() && (!Brain || Brain->WindingUpAbility == INDEX_NONE))
	{
		// A WARNING GIVEN UP, by a stun or by fear. A blow that lands takes its own away.
		DismissItsMarkers();
		StareWays.Reset();
	}
	StepTheEyes(DeltaSeconds);
	StepTheCamera();
}

bool ACataclysmWatcherCharacter::FightsSomebody() const
{
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	return Brain && IsValid(Brain->CurrentTarget) && !TakesNoHostileAction();
}

// ----------------------------------------------------------------------
// The eyes it drops. Beside its attacks: dropping one takes no attack's place.
// ----------------------------------------------------------------------

TArray<ACataclysmDroppedEyeCharacter*> ACataclysmWatcherCharacter::EyesLying() const
{
	TArray<ACataclysmDroppedEyeCharacter*> Lying;
	for (const TWeakObjectPtr<ACataclysmDroppedEyeCharacter>& Eye : Eyes)
	{
		if (Eye.IsValid() && !UCataclysmSkillEffects::IsDead(Eye.Get()))
		{
			Lying.Add(Eye.Get());
		}
	}
	return Lying;
}

void ACataclysmWatcherCharacter::StepTheEyes(float DeltaSeconds)
{
	// THE CLOCK STANDS while it sleeps, has nobody to fight or cannot act.
	if (!FightsSomebody() || UCataclysmSkillEffects::CannotAct(this))
	{
		return;
	}
	SecondsToTheNextEye -= DeltaSeconds;
	if (SecondsToTheNextEye <= 0.0f && EyesLying().Num() < MostEyes && DropAnEye())
	{
		SecondsToTheNextEye = SecondsBetweenEyes;
	}
}

ACataclysmDroppedEyeCharacter* ACataclysmWatcherCharacter::DropAnEye()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	// ON ITS ONE SIDE AND THEN ON THE OTHER, and where a wall is too near, behind it or before it.
	const FVector Side = GetActorRightVector().GetSafeNormal2D() * (EyesDropped % 2 == 0 ? 1.0 : -1.0);
	const FVector Ahead = GetActorForwardVector().GetSafeNormal2D();
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	for (const FVector& Way : {Side, -Side, -Ahead, Ahead})
	{
		if (ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, EyeLiesFromItsMiddleCm) < EyeLiesFromItsMiddleCm)
		{
			continue;
		}
		const FVector Where = ACataclysmEnemyController::FloorUnder(this, Feet + Way * EyeLiesFromItsMiddleCm)
			+ FVector(0.0, 0.0, FCataclysmVoidBodies::DroppedEye().CapsuleHalfHeightCm + 2.0);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmDroppedEyeCharacter* Eye = World->SpawnActor<ACataclysmDroppedEyeCharacter>(
			ACataclysmDroppedEyeCharacter::StaticClass(), Where, GetActorRotation(), Spawn);
		if (!Eye)
		{
			return nullptr;
		}
		// OF ITS SIDE AND ITS CATACLYSM, WORTH NOTHING, and marked as a rule's, so no save keeps it: it lies 15 seconds.
		Eye->SetGenericTeamId(GetGenericTeamId());
		Eye->DamageType = DamageType;
		Eye->bDiesUnpaid = true;
		Eye->bRaisedByARule = true;
		// ITS OWN FIGURES AND NOT WHAT THE FLOOR'S RULES MADE OF THEM. The rules that raise other creatures' damage leave out
		// what a rule set down (`ACataclysmFloorSourceCharacter`), so the eye burns with the Watcher's own damage: ruled by the
		// coordinating session, 2026-12-23. March of Progress alone raises everything hostile, the eye too, and would count
		// twice. Health a rule gave the Watcher is the Watcher's alone. An illusion's eye is one too, or a harmless Watcher's
		// eyes would burn.
		float HealthScale = 1.0f;
		float DamageScale = 1.0f;
		float ArmourScale = 1.0f;
		RarityScaling(HealthScale, DamageScale, ArmourScale);
		Eye->SetHealth(GetStartingMaxHealth() * HealthScale * EyeHealthShare);
		Eye->SetAttackDamage(OwnAttackDamage());
		Eye->SetIsAnIllusion(IsAnIllusion());
		Eyes.RemoveAll([](const TWeakObjectPtr<ACataclysmDroppedEyeCharacter>& One) { return !One.IsValid(); });
		Eyes.Add(Eye);
		++EyesDropped;
		return Eye;
	}
	return nullptr;
}

void ACataclysmWatcherCharacter::EndItsEyes()
{
	for (const TWeakObjectPtr<ACataclysmDroppedEyeCharacter>& Eye : Eyes)
	{
		if (Eye.IsValid())
		{
			Eye->Destroy();
		}
	}
	Eyes.Reset();
}

// ----------------------------------------------------------------------
// The camera, its end, and its clips
// ----------------------------------------------------------------------

void ACataclysmWatcherCharacter::StepTheCamera()
{
	bool bIsHere = false;
	for (TActorIterator<ACataclysmPlayerCharacter> It(GetWorld()); It; ++It)
	{
		bIsHere |= !UCataclysmSkillEffects::IsDead(*It)
			&& FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < WatcherFightReachesCm;
	}
	KeepTheFightsCamera(bIsHere && FightsSomebody());
}

void ACataclysmWatcherCharacter::DismissItsMarkers()
{
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : AttackMarkers)
	{
		if (Marker.IsValid())
		{
			Marker->Dismiss();
		}
	}
	AttackMarkers.Reset();
}

void ACataclysmWatcherCharacter::HandleDeath()
{
	Super::HandleDeath();
	// ONLY IF IT DIED: Super refuses a creature that is nobody's target.
	if (!UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	DismissItsMarkers();
	EndItsEyes();
	// AND SNAP'S WARNING, which its brain draws and not it.
	if (ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
	{
		Brain->CancelWindUp();
	}
	KeepTheFightsCamera(false);
}

void ACataclysmWatcherCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DismissItsMarkers();
	EndItsEyes();
	KeepTheFightsCamera(false);
	Super::EndPlay(EndPlayReason);
}

void ACataclysmWatcherCharacter::StartPendingWindUpClip()
{
	if (PendingWindUpAbility == INDEX_NONE)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const TArray<FCataclysmEnemyAbility> Abilities = EnemyAbilities();
	if (!World || !Brain || Brain->WindingUpAbility != PendingWindUpAbility || !Abilities.IsValidIndex(PendingWindUpAbility))
	{
		PendingWindUpAbility = INDEX_NONE;
		return;
	}
	const FCataclysmVoidClip* Clip = FCataclysmVoidBodies::Watcher().ClipOf(Abilities[PendingWindUpAbility].Name);
	const float Strike = Clip ? Clip->StrikeSeconds : 0.0f;
	const float LandsAfter = Brain->WindUpLandsAt - WindUpBeganAtSeconds;
	if (World->GetTimeSeconds() - WindUpBeganAtSeconds + UE_KINDA_SMALL_NUMBER
		< StrikeAlignedDelaySeconds(Strike, LandsAfter, MinimumPlayRate, MaximumPlayRate))
	{
		return;
	}
	UAnimSequence* Animation = AttackClips.IsValidIndex(PendingWindUpAbility) ? AttackClips[PendingWindUpAbility].Get() : nullptr;
	PendingWindUpAbility = INDEX_NONE;
	PlayOneShotAtRate(Animation, StrikeAlignedPlayRate(Strike, LandsAfter, MinimumPlayRate, MaximumPlayRate));
	bWindUpsClipPlays = true;
}

bool ACataclysmWatcherCharacter::ResolveBody(bool bIncludeAnimation)
{
	const FCataclysmVoidBody& Wears = FCataclysmVoidBodies::Watcher();
	USkeletalMeshComponent* MeshComponent = GetMesh();
	USkeletalMesh* Body = MeshComponent ? Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(Wears.MeshPath)) : nullptr;
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(Wears.MeshPath), LogCataclysm, Warning,
				TEXT("The Watcher's art was not found at %s, so it is keeping the placeholder cylinder. This is expected "
					 "without that art; see game/docs/enemy-source-assets.md."),
				Wears.MeshPath);
		return false;
	}
	MeshComponent->SetSkeletalMesh(Body);
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -Wears.CapsuleHalfHeightCm),
												  FRotator(0.0f, -90.0f, 0.0f));
	MeshComponent->SetRelativeScale3D(FVector(Wears.MeshScale));
	if (bIncludeAnimation)
	{
		const auto Load = [&Wears](const TCHAR* Name) -> UAnimSequence*
		{
			return Name ? Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(Wears.AnimationFolder, Name)).TryLoad()) : nullptr;
		};
		AwakeIdle = Load(Wears.Idle);
		AsleepIdle = Load(Wears.Asleep);
		IdleAnimation = AwakeIdle;
		JogAnimation = Load(Wears.Walk);
		DeathAnimations.Reset();
		DeathAnimations.Add(Load(Wears.Death));
		// WHAT THE GATEKEEPER PLAYS IN A PHASE CHANGE, which this keeps (`PlayPhaseChangeClip`), is its Soulfall's clip.
		SoulfallAnimation = Load(Wears.PhaseChange);
		AttackClips.Reset();
		for (const FCataclysmEnemyAbility& Attack : EnemyAbilities())
		{
			const FCataclysmVoidClip* Clip = Wears.ClipOf(Attack.Name);
			AttackClips.Add(Load(Clip ? Clip->Clip : nullptr));
		}
		LoadHitReactionClips();
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);
		if (!AwakeIdle || !JogAnimation || AttackClips.Contains(nullptr))
		{
			UE_LOG(LogCataclysm, Warning, TEXT("The Watcher: at least one of its clips did not load from %s."),
				   Wears.AnimationFolder);
		}
	}
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	return true;
}
