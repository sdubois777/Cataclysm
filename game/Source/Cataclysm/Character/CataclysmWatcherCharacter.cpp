// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWatcherCharacter.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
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
	// IT DOES NOT FLINCH, and must not keep the Gatekeeper's four clips either.
	HitReactionClipPaths.Reset();
	if (Body.Struck[0])
	{
		SetHitReactionClipsIn(Body.AnimationFolder, Body.Struck[0], Body.Struck[1], Body.Struck[2], Body.Struck[3]);
	}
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

FVector ACataclysmWatcherCharacter::FromItsMiddle(const FCataclysmVoidEye& Eye, const FVector& Facing) const
{
	// THE TABLE'S MEASURES are those at the Boss rung, whose size is one over the size the mesh is worn at.
	const double Size = GetActorScale3D().X * FCataclysmVoidBodies::Watcher().MeshScale;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Facing);
	return (Facing * Eye.AheadCm + Right * Eye.RightCm) * Size;
}

TArray<ACataclysmWatcherCharacter::FStare> ACataclysmWatcherCharacter::StaresAt(const FVector& AimedAt, FVector& OutFacing) const
{
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Watcher();
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Way = WatcherWayTo(Feet, AimedAt, Forward);
	const double Away = FVector::Dist2D(Feet, AimedAt);
	const auto EyeAt = [&Body](int32 Index) { return Body.Eyes.IsValidIndex(Index) ? Body.Eyes[Index] : FCataclysmVoidEye(); };

	// WHICH EYE LOOKS AT THEM: the one for which it turns least. An eye beside its middle looks past it, so its body faces a
	// little further round for the wedge's middle to go through that place.
	OutFacing = Forward;
	double Least = TNumericLimits<double>::Max();
	const TArray<FVector> Looks = WaysItLooks(FVector::ForwardVector, HasThreeEyes());
	for (int32 Index = 0; Index < Looks.Num(); ++Index)
	{
		const FVector From = FromItsMiddle(EyeAt(Index), FVector::ForwardVector);
		const double Beside = Looks[Index].X * From.Y - Looks[Index].Y * From.X;
		const double Bearing = Looks[Index].Rotation().Yaw
			+ FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Beside / FMath::Max(Away, 1.0), -1.0, 1.0)));
		const FVector Facing = Way.RotateAngleAxis(-Bearing, FVector::UpVector);
		const double Turns = FMath::Abs(FMath::FindDeltaAngleDegrees(Forward.Rotation().Yaw, Facing.Rotation().Yaw));
		if (Turns < Least)
		{
			Least = Turns;
			OutFacing = Facing;
		}
	}

	TArray<FStare> Made;
	const TArray<FVector> Ways = WaysItLooks(OutFacing, HasThreeEyes());
	for (int32 Index = 0; Index < Ways.Num(); ++Index)
	{
		const FVector Out = FromItsMiddle(EyeAt(Index), OutFacing);
		// THE WEDGE'S FARTHEST CORNER is the one whose way lies nearest to the way from its middle to the eye.
		const double Between = Out.IsNearlyZero()
			? 0.0
			: FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Out.GetSafeNormal2D(), Ways[Index]), -1.0, 1.0)));
		const double Along = Out.Size2D() * FMath::Cos(FMath::DegreesToRadians(FMath::Max(0.0, Between - StareAngleDegrees * 0.5)));
		FStare& One = Made.AddDefaulted_GetRef();
		One.From = Feet + Out;
		One.Way = Ways[Index];
		One.ReachCm = static_cast<float>(
			-Along + FMath::Sqrt(Along * Along - Out.SizeSquared2D() + FMath::Square(static_cast<double>(StareReachCm))));
	}
	return Made;
}

void ACataclysmWatcherCharacter::FaceForTheBlow(const FVector& Way)
{
	FacingForTheBlow = Way.GetSafeNormal2D();
	if (AController* Its = GetController(); Its && !FacingForTheBlow.IsZero())
	{
		// ITS BRAIN HAS JUST FACED THE PLAYER and turns it no more until the blow has fallen.
		GetCharacterMovement()->bOrientRotationToMovement = false;
		GetCharacterMovement()->bUseControllerDesiredRotation = true;
		Its->SetControlRotation(FacingForTheBlow.Rotation());
	}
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
	FacingForTheBlow = FVector::ZeroVector;
	const UWorld* World = GetWorld();
	const TArray<FCataclysmEnemyAbility> Abilities = EnemyAbilities();
	if (!World || !Abilities.IsValidIndex(Index))
	{
		return;
	}
	WindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
	PendingWindUpAbility = Index;
	PendingClip = FCataclysmVoidBodies::Watcher().ClipOf(Abilities[Index].Name);

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const FVector AimedAt = Brain && Brain->WindingUpAbility == Index
		? Brain->WindUpAimedAt
		: ACataclysmEnemyController::FloorUnder(this, (Target ? Target : this)->GetActorLocation());
	// EACH OUTLASTS THE BLOW BY A THOUGHT, as its brain's own do; the blow takes it away.
	constexpr float Beyond = ACataclysmEnemyController::ThinkIntervalSeconds;
	if (Index == StareAbility)
	{
		FVector Facing;
		Stares = StaresAt(AimedAt, Facing);
		FaceForTheBlow(Facing);
		Light.Grow(StareWarningSeconds, /*ThenStaysSeconds=*/0.0f);
		for (const FStare& One : Stares)
		{
			AttackMarkers.Add(ACataclysmTelegraphMarker::ShowCone(this, One.From, One.Way, One.ReachCm, StareAngleDegrees,
																  StareWarningSeconds + Beyond));
		}
	}
	else if (Index == StampAbility)
	{
		AttackMarkers.Add(
			ACataclysmTelegraphMarker::ShowCircle(this, AimedAt, StampRadiusCm, StampWarningSeconds + Beyond));
		// WITH THE LIMB OF THE QUARTER THE MARK LIES IN, and its body turns until that limb comes down on it: an eighth of a
		// circle at most, 0.9 s at its speed.
		const FVector Way = WatcherWayTo(GetActorLocation(), AimedAt, GetActorForwardVector());
		const float Bearing = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Way.Rotation().Yaw);
		PendingClip = FCataclysmVoidBodies::Watcher().ClipToward(Abilities[Index].Name, Bearing);
		FaceForTheBlow(PendingClip ? Way.RotateAngleAxis(-PendingClip->TowardDegrees, FVector::UpVector) : Way);
	}
}

void ACataclysmWatcherCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	UWorld* World = GetWorld();
	DismissItsMarkers();
	PendingWindUpAbility = INDEX_NONE;
	FacingForTheBlow = FVector::ZeroVector;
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
		if (Stares.IsEmpty())
		{
			// BEGUN WITH NO WARNING OF ITS OWN: an echo of the past makes its one attack so.
			FVector Facing;
			Stares = StaresAt(AimedAt, Facing);
		}
		TArray<AActor*> Caught;
		for (const FStare& Stare : Stares)
		{
			// ONCE EACH, though the wedges lie apart: a wide body beside it can reach into two.
			for (AActor* One : UCataclysmTargeting::FindEnemiesInCone(World, this, Stare.From, Stare.Way, Stare.ReachCm,
																	  StareAngleDegrees))
			{
				Caught.AddUnique(One);
			}
		}
		Stares.Reset();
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
	// BEFORE THE LOOP IS CHOSEN, which asks both.
	StepItsShoulders(DeltaSeconds);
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
		Stares.Reset();
		FacingForTheBlow = FVector::ZeroVector;
		Light.Fall();
	}
	Light.Step(GetMesh(), DeltaSeconds);
	StepTheEyes(DeltaSeconds);
	ShowItsMouth();
	StepTheCamera();
}

bool ACataclysmWatcherCharacter::FightsSomebody() const
{
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	return Brain && IsValid(Brain->CurrentTarget) && !TakesNoHostileAction();
}

// ----------------------------------------------------------------------
// The eyes it drops. Between two attacks: it spits one while no attack of its runs, and begins none until the eye has left.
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
		if (SpitSecondsLeft > 0.0f)
		{
			// STOPPED BEFORE IT LEFT ITS MOUTH: it spits it as soon as it can.
			SpitSecondsLeft = 0.0f;
			SecondsToTheNextEye = 0.0f;
		}
		return;
	}
	SecondsToTheNextEye -= DeltaSeconds;
	if (SpitSecondsLeft > 0.0f)
	{
		SpitSecondsLeft -= DeltaSeconds;
		if (SpitSecondsLeft <= 0.0f)
		{
			SpitSecondsLeft = 0.0f;
			DropAnEye();
		}
		return;
	}
	// BETWEEN TWO ATTACKS, because it has one mouth and one body: an attack it has begun is finished first.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	FVector Place;
	if (SecondsToTheNextEye > 0.0f || EyesLying().Num() >= MostEyes || IsChangingPhase()
		|| (Brain && Brain->WindingUpAbility != INDEX_NONE) || !FindsAPlaceForAnEye(Place))
	{
		return;
	}
	SecondsToTheNextEye = SecondsBetweenEyes;
	const FCataclysmVoidClip& Spit = FCataclysmVoidBodies::Watcher().Spit;
	SpitSecondsLeft = Spit.StrikeSeconds;
	PlayOneShotAtRate(ClipNow(Spit.Clip), 1.0f);
	// ONCE THE EYE HAS LEFT it may walk out of the rest, as out of an attack's; until then it counts as attacking.
	bWindUpsClipPlays = true;
	if (SpitSecondsLeft <= 0.0f)
	{
		DropAnEye();
	}
}

int32 ACataclysmWatcherCharacter::NextSpitBone() const
{
	const TArray<FName>& Bones = FCataclysmVoidBodies::Watcher().SpitBones;
	const TArray<ACataclysmDroppedEyeCharacter*> Lying = EyesLying();
	return FMath::Max(0, Bones.IndexOfByPredicate([&Lying](FName Bone)
	{
		return !Lying.ContainsByPredicate([Bone](const ACataclysmDroppedEyeCharacter* Eye) { return Eye->FromBone == Bone; });
	}));
}

bool ACataclysmWatcherCharacter::FindsAPlaceForAnEye(FVector& OutPlace) const
{
	const UWorld* World = GetWorld();
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Watcher();
	const int32 Bone = NextSpitBone();
	// TO THE SIDE OF THE MOUTH IT LEAVES, and from there on round it to either hand; nearer to it only when nothing is free.
	const double Side = Body.SpitFrom.IsValidIndex(Bone) && Body.SpitFrom[Bone].RightCm < 0.0f ? -90.0 : 90.0;
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const TArray<ACataclysmDroppedEyeCharacter*> Lying = EyesLying();
	constexpr int32 Ways = 16;
	for (float Out = EyeLiesFromItsMiddleCm; Out >= EyeLiesAtLeastCm; Out -= EyeLiesNearerByCm)
	{
		for (int32 Step = 0; Step < Ways; ++Step)
		{
			const double Turn = 360.0 / Ways * ((Step + 1) / 2) * (Step % 2 ? 1.0 : -1.0);
			const FVector Way = GetActorForwardVector().GetSafeNormal2D().RotateAngleAxis(Side + Turn, FVector::UpVector);
			const FVector Where = Feet + Way * Out;
			if (ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, Out) >= Out
				&& !Lying.ContainsByPredicate([&Where](const ACataclysmDroppedEyeCharacter* Eye)
				   { return FVector::Dist2D(Eye->GetActorLocation(), Where) < BetweenItsEyesCm; }))
			{
				OutPlace = ACataclysmEnemyController::FloorUnder(this, Where);
				return true;
			}
		}
	}
	return false;
}

void ACataclysmWatcherCharacter::ShowItsMouth()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body)
	{
		return;
	}
	TArray<FName> Gone;
	for (const ACataclysmDroppedEyeCharacter* Eye : EyesLying())
	{
		Gone.Add(Eye->FromBone);
	}
	for (const FName& Bone : FCataclysmVoidBodies::Watcher().SpitBones)
	{
		const bool bGone = Gone.Contains(Bone);
		if (bGone && !HiddenBones.Contains(Bone))
		{
			Body->HideBoneByName(Bone, EPhysBodyOp::PBO_None);
			HiddenBones.Add(Bone);
		}
		else if (!bGone && HiddenBones.Remove(Bone) > 0)
		{
			Body->UnHideBoneByName(Bone);
		}
	}
}

ACataclysmDroppedEyeCharacter* ACataclysmWatcherCharacter::DropAnEye()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	FVector Place;
	if (!FindsAPlaceForAnEye(Place))
	{
		return nullptr;
	}
	const FCataclysmVoidBody& Wears = FCataclysmVoidBodies::Watcher();
	const int32 Bone = NextSpitBone();
	const FVector Where = Place + FVector(0.0, 0.0, FCataclysmVoidBodies::DroppedEye().CapsuleHalfHeightCm + 2.0);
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
	// OUT OF THE MOUTH, whose place for it stays empty until it is gone.
	if (Wears.SpitBones.IsValidIndex(Bone))
	{
		Eye->FromBone = Wears.SpitBones[Bone];
		const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
		Eye->ShowItFlyFrom(Feet + FromItsMiddle(Wears.SpitFrom[Bone], GetActorForwardVector().GetSafeNormal2D())
						   + FVector(0.0, 0.0, Wears.SpitFrom[Bone].HighCm * GetActorScale3D().X * Wears.MeshScale));
	}
	ShowItsMouth();
	return Eye;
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
	ShowItsMouth();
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
	SpitSecondsLeft = 0.0f;
	EndItsEyes();
	FCataclysmVoidLight::GoOut(GetMesh());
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
	if (!World || !Brain || Brain->WindingUpAbility != PendingWindUpAbility)
	{
		PendingWindUpAbility = INDEX_NONE;
		return;
	}
	const float Strike = PendingClip ? PendingClip->StrikeSeconds : 0.0f;
	const float LandsAfter = Brain->WindUpLandsAt - WindUpBeganAtSeconds;
	if (World->GetTimeSeconds() - WindUpBeganAtSeconds + UE_KINDA_SMALL_NUMBER
		< StrikeAlignedDelaySeconds(Strike, LandsAfter, MinimumPlayRate, MaximumPlayRate))
	{
		return;
	}
	PendingWindUpAbility = INDEX_NONE;
	PlayOneShotAtRate(PendingClip ? ClipNow(PendingClip->Clip) : nullptr,
					  StrikeAlignedPlayRate(Strike, LandsAfter, MinimumPlayRate, MaximumPlayRate));
	bWindUpsClipPlays = true;
}

UAnimSequence* ACataclysmWatcherCharacter::ClipNow(const TCHAR* Name) const
{
	if (!Name)
	{
		return nullptr;
	}
	const TCHAR* Ending = FCataclysmVoidBodies::Watcher().OpenedEnding;
	const TObjectPtr<UAnimSequence>* Opened =
		bShouldersOpen && Ending ? Clips.Find(FName(FString(Name) + Ending)) : nullptr;
	// ONE THAT DID NOT LOAD is an empty entry: the clip with shut shoulders is better than none.
	const TObjectPtr<UAnimSequence>* Found = Opened && *Opened ? Opened : Clips.Find(FName(Name));
	return Found ? Found->Get() : nullptr;
}

void ACataclysmWatcherCharacter::PlayPhaseChangeClip(float Seconds)
{
	// NOT OVER AN ATTACK IT HAS BEGUN, whose clip shows the player when it lands. `StepItsShoulders` opens them after it.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (PendingWindUpAbility == INDEX_NONE && (!Brain || Brain->WindingUpAbility == INDEX_NONE))
	{
		OpenItsShoulders(Seconds);
	}
}

void ACataclysmWatcherCharacter::OpenItsShoulders(float WithinSeconds)
{
	if (bShouldersOpen)
	{
		return;
	}
	PlayOneShot(ClipNow(FCataclysmVoidBodies::Watcher().PhaseChange), WithinSeconds);
	bShouldersOpen = true;
	if (SpitSecondsLeft > 0.0f)
	{
		// ONE MOVEMENT AT A TIME: the eye it was about to spit comes after this.
		SpitSecondsLeft = 0.0f;
		SecondsToTheNextEye = 0.0f;
	}
	DeathAnimations = {ClipNow(FCataclysmVoidBodies::Watcher().Death)};
}

void ACataclysmWatcherCharacter::StepItsShoulders(float DeltaSeconds)
{
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (HasThreeEyes() && !bShouldersOpen && !bAsleepForTheFloorRule && !UCataclysmSkillEffects::IsDead(this)
		&& PendingWindUpAbility == INDEX_NONE && (!Brain || Brain->WindingUpAbility == INDEX_NONE))
	{
		OpenItsShoulders(PhaseChangeLengthSeconds());
		// BEGUN LATE, it can last beyond the phase change that holds it in its place: then it walks out of the rest.
		bWindUpsClipPlays = true;
	}
	// HOW FAST IT TURNS, evened out over a tenth of a second.
	const float Yaw = static_cast<float>(GetActorRotation().Yaw);
	if (DeltaSeconds > UE_SMALL_NUMBER)
	{
		// ONE PUT ANOTHER WAY ROUND, as it is when it is set down, has not turned there.
		const float Turned = FMath::FindDeltaAngleDegrees(FacedYaw, Yaw) / DeltaSeconds;
		TurnsNow = FMath::Lerp(TurnsNow, FMath::Abs(Turned) > TurnsDegreesPerSecond * 4.0f ? 0.0f : Turned,
							   FMath::Min(1.0f, DeltaSeconds * 10.0f));
	}
	FacedYaw = Yaw;
}

void ACataclysmWatcherCharacter::BeginsToWake()
{
	if (bRises)
	{
		return;
	}
	bRises = true;
	PlayOneShotAtRate(ClipNow(FCataclysmVoidBodies::Watcher().Rise), 1.0f);
}

bool ACataclysmWatcherCharacter::ChooseItsLoop(bool bWalking, UAnimSequence*& Loop, float& Rate) const
{
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Watcher();
	const bool bPlayedATurn = bPlaysATurn;
	bPlaysATurn = false;
	Rate = 1.0f;
	if (bAsleepForTheFloorRule && !bRises && Body.Asleep)
	{
		Loop = ClipNow(Body.Asleep);
		return false;
	}
	if (bWalking)
	{
		Loop = ClipNow(Body.Walk);
		// `WalkSpeedCmPerSecond` IS THE MADE BODY'S, which the mesh wears at `MeshScale` and its rarity grows: 1 on the Boss rung.
		const float StrideCmPerSecond = Body.WalkSpeedCmPerSecond * Body.MeshScale;
		Rate = StepRateAtItsSize(
			StrideCmPerSecond > 0.0f ? static_cast<float>(GetVelocity().Size2D()) / StrideCmPerSecond : 1.0f, MinimumPlayRate,
			MaximumPlayRate);
		return true;
	}
	// ON THE SPOT IT STEPS ROUND. A turn once begun goes on until it nearly stands, or it would change its clip at every step.
	if (FMath::Abs(TurnsNow) > (bPlayedATurn ? 5.0f : 15.0f))
	{
		if (UAnimSequence* Turn = ClipNow(TurnsNow > 0.0f ? Body.TurnRight : Body.TurnLeft))
		{
			bPlaysATurn = true;
			Loop = Turn;
			Rate = FMath::Clamp(FMath::Abs(TurnsNow) / TurnsDegreesPerSecond, 0.4f, 1.5f);
			return true;
		}
	}
	Loop = ClipNow(Body.Idle);
	return false;
}

bool ACataclysmWatcherCharacter::ResolveBody(bool bIncludeAnimation)
{
	const FCataclysmVoidBody& Wears = FCataclysmVoidBodies::Watcher();
	// ITS EYES' FILES TOO, so that the first one is an eye as it leaves the mouth.
	FCataclysmReadyAssets::LoadAhead(ACataclysmDroppedEyeCharacter::Files(), /*bWait=*/false);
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
		Clips.Reset();
		int32 Missing = 0;
		for (const TCHAR* Name : Wears.EveryClip())
		{
			Clips.Add(FName(Name), Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(Wears.AnimationFolder, Name)).TryLoad()));
			Missing += Clips[FName(Name)] ? 0 : 1;
			// NOT EVERY MOVEMENT IS MADE WITH OPEN SHOULDERS: it never sleeps or wakes with them.
			if (Wears.OpenedEnding && !Wears.HasNoOpenedClip(Name))
			{
				const FString Opened = FString(Name) + Wears.OpenedEnding;
				Clips.Add(FName(Opened), Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(Wears.AnimationFolder, *Opened)).TryLoad()));
				Missing += Clips[FName(Opened)] ? 0 : 1;
			}
		}
		IdleAnimation = ClipNow(Wears.Idle);
		JogAnimation = ClipNow(Wears.Walk);
		DeathAnimations = {ClipNow(Wears.Death)};
		LoadHitReactionClips();
		if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::UseOn(MeshComponent))
		{
			Plays->LoopBlendSeconds = Wears.LoopBlendSeconds;
		}
		if (Missing > 0)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("The Watcher: %d of its clips did not load from %s."), Missing,
				   Wears.AnimationFolder);
		}
	}
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	return true;
}
