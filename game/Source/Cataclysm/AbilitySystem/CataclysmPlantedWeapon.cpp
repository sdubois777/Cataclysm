// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/StaticMeshComponent.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Cataclysm.h"
// For emptying and refilling the character's hands while the sword is standing
// in the ground. Issue #1141.
#include "Character/CataclysmPlayerCharacter.h"
#include "Animation/AnimInstance.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

ACataclysmPlantedWeapon::ACataclysmPlantedWeapon()
{
	// Nothing to do per frame. It counts a second at a time on a timer, and a
	// tick would run that sixty times more often for the same result. The same
	// reason ACataclysmGroundZone and ACataclysmTether give.
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// See the header. Without a root component the actor has no position and the
	// eruption would go off at the world origin rather than at the sword.
	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);
}

ACataclysmPlantedWeapon* ACataclysmPlantedWeapon::Plant(
	AActor* InCaster, const FVector& Asked, const FString& InWeaponType,
	ACataclysmGroundZone* InFire, float InMorePerSecond)
{
	if (!IsValid(InCaster))
	{
		return nullptr;
	}

	UWorld* World = InCaster->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// ONE SWORD AT A TIME. A character who somehow reaches here holding one
	// already would otherwise leave the first standing with nothing able to
	// reach it, because `HeldBy` answers with whichever the world iterator found
	// first. Nothing in the game can do this today -- the skill that plants is
	// still running while the sword stands, so a second press goes to
	// `InputPressed` rather than to a second activation -- and it is refused here
	// rather than assumed impossible.
	if (ACataclysmPlantedWeapon* Already = HeldBy(InCaster))
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s already has a %s in the ground, so a second was not "
				 "planted."),
			*GetNameSafe(InCaster), *Already->WeaponType);
		return nullptr;
	}

	// IN GROUND, never over a town's depth, and far enough in for its owner to walk up to it.
	constexpr float GroundInsideCm = 40.0f;
	const FVector Where = UCataclysmMovement::NearestGround(World, Asked, GroundInsideCm);

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = InCaster;
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// SPAWNED DEFERRED, FOR THE REASON `ACataclysmTether::Bind` GIVES AND ISSUE
	// #1153 RECORDS. `SpawnActor` runs `BeginPlay` before it returns, so anything
	// written onto the actor on the line after it is written too late for
	// `BeginPlay` to see. This actor's `BeginPlay` starts the counting timer and
	// empties the caster's hands, and both need the caster and the weapon type to
	// be set already.
	ACataclysmPlantedWeapon* Sword =
		World->SpawnActorDeferred<ACataclysmPlantedWeapon>(
			ACataclysmPlantedWeapon::StaticClass(),
			FTransform(FRotator::ZeroRotator, Where),
			InCaster, /*Instigator=*/nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Sword)
	{
		return nullptr;
	}

	Sword->Caster = InCaster;
	Sword->WeaponType = InWeaponType;
	Sword->Fire = InFire;
	Sword->MorePerSecond = InMorePerSecond;
	Sword->FireStartedAt = IsValid(InFire) ? InFire->DamagePerTick : 0.0f;

	Sword->FinishSpawning(FTransform(FRotator::ZeroRotator, Where));

	UE_LOG(LogCataclysm, Verbose,
		TEXT("%s drove a %s into the ground at %s; it fights unarmed until it "
			 "is pulled free."),
		*GetNameSafe(InCaster), *InWeaponType, *Where.ToCompactString());

	return Sword;
}

ACataclysmPlantedWeapon* ACataclysmPlantedWeapon::HeldBy(const AActor* Who)
{
	if (!IsValid(Who))
	{
		return nullptr;
	}

	UWorld* World = Who->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ACataclysmPlantedWeapon> It(World); It; ++It)
	{
		ACataclysmPlantedWeapon* Sword = *It;
		if (IsValid(Sword) && Sword->Caster.Get() == Who)
		{
			return Sword;
		}
	}

	return nullptr;
}

void ACataclysmPlantedWeapon::GrowHotter()
{
	++SecondsStood;
	if (LooksFullAtSeconds > 0.0f)
	{
		FCataclysmSkillVisuals::SetStrength(Looks, SecondsStood / LooksFullAtSeconds);
		GlowTheCracks(SecondsStood / LooksFullAtSeconds);
	}

	ACataclysmGroundZone* Patch = Fire.Get();
	if (!IsValid(Patch) || MorePerSecond <= 0.0f || FireStartedAt <= 0.0f)
	{
		// A plant that left no burning ground still counts its seconds, because
		// the eruption reads the same count. Nothing in the design does this --
		// Buried Fire is the only row that plants and it states GroundRadius,
		// GroundDuration and GroundPercent -- so this is the case where the
		// imported table is older than the sheet.
		return;
	}

	// FROM THE FIGURE THE PATCH STARTED AT. See the header: raising the figure
	// it has now would compound, and the design's `more` bucket is a rate
	// multiplied by a count.
	Patch->DamagePerTick =
		FireStartedAt * (1.0f + MorePerSecond * SecondsStood / 100.0f);
}

void ACataclysmPlantedWeapon::BeginPlay()
{
	Super::BeginPlay();

	// EMPTY HANDS ARE THE VISIBLE HALF OF "YOU FIGHT UNARMED UNTIL YOU DO". The
	// refused skills are the half that matters and neither can be seen without
	// the other: a character swinging a greatsword it has left in the ground
	// reads as the skill not having worked.
	RedrawTheHandsOf(Caster.Get());

	// AND THE STATS ARE THE OTHER HALF, since 2026-10-05. Issue #1166: until then the character went on swinging for
	// the buried weapon's damage, because the item is still worn. `LeavesUnarmed` answers yes from here on, so this
	// refresh is the one that takes the weapon's lines out and puts the unarmed base in.
	RefreshTheStatsOf(Caster.Get());

	if (UWorld* World = GetWorld())
	{
		// FIRST COUNT A FULL SECOND IN, because no time has passed at the moment
		// the sword goes in. Counting at once would make a sword pulled free
		// immediately erupt as though it had stood for a second.
		World->GetTimerManager().SetTimer(
			CountTimer, this, &ACataclysmPlantedWeapon::GrowHotter,
			SecondsPerCount, /*bLoop=*/true, /*InFirstDelay=*/SecondsPerCount);
	}
}

void ACataclysmPlantedWeapon::ReturnAfter(float Seconds)
{
	UWorld* World = GetWorld();
	if (!World || Seconds <= 0.0f)
	{
		return;
	}
	World->GetTimerManager().SetTimer(ReturnTimer, this, &ACataclysmPlantedWeapon::ComeBack, Seconds,
									  /*bLoop=*/false);
	bComesBackByItself = true;
}

void ACataclysmPlantedWeapon::ComesBackAs(FName SkillRow, FName DamageType)
{
	SeenComingBackAs = SkillRow;
	SeenComingBackIn = DamageType;
}

void ACataclysmPlantedWeapon::ShowItComeBack(AActor& Whose, FName SkillRow, FName DamageType, const FVector& From)
{
	if (UCataclysmSkillEffects::IsDead(&Whose) || !FCataclysmSkillVisuals::HasFor(SkillRow, ECataclysmVisualMoment::Recalled))
	{
		return;
	}
	FCataclysmVisualPlace Place;
	Place.At = From;
	Place.Toward = Whose.GetActorLocation();
	Place.Body = &Whose;
	FCataclysmSkillVisuals::Play(&Whose, SkillRow, ECataclysmVisualMoment::Recalled, DamageType, Place);

	// AND ITS USER PULLS, unless the body is busy with another skill: the sword comes back in any case.
	ACataclysmPlayerCharacter* const Player = Cast<ACataclysmPlayerCharacter>(&Whose);
	const UAnimInstance* const Anim = Player && Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	const FCataclysmSkillMovement* const Last = Player ? Player->LastMovementBegun() : nullptr;
	if (Anim && (!Anim->IsAnyMontagePlaying() || (Last && SkillRow == FName(Last->SkillRow))))
	{
		Player->PlaySkillMovement(SkillRow, ECataclysmMovementPart::End);
	}
}

void ACataclysmPlantedWeapon::WaitToBeFetched()
{
	bWaitsToBeFetched = true;
}

bool ACataclysmPlantedWeapon::FetchNear(AActor* Taker)
{
	ACataclysmPlantedWeapon* Lying = HeldBy(Taker);
	if (!Lying || !Lying->bWaitsToBeFetched
		|| FVector::DistSquared2D(Lying->GetActorLocation(), Taker->GetActorLocation()) > FMath::Square(FetchReachCm))
	{
		return false;
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("%s walked over their %s and took it up again."), *GetNameSafe(Taker),
		   *Lying->WeaponType);
	// DESTROYED, WHICH IS THE WHOLE OF IT, as `ComeBack` is: `EndPlay` fills the hands and gives the stats back.
	Lying->Destroy();
	return true;
}

int32 ACataclysmPlantedWeapon::ReturnEveryWeaponWaitingToBeFetched(UWorld& World)
{
	// GATHERED FIRST AND DESTROYED AFTER, for the reason `FloorContentsDestroyEvery` gives.
	TArray<ACataclysmPlantedWeapon*> Doomed;
	for (TActorIterator<ACataclysmPlantedWeapon> It(&World); It; ++It)
	{
		if (IsValid(*It) && It->bWaitsToBeFetched)
		{
			Doomed.Add(*It);
		}
	}
	for (ACataclysmPlantedWeapon* Lying : Doomed)
	{
		Lying->Destroy();
	}
	return Doomed.Num();
}

void ACataclysmPlantedWeapon::ShowAs(const FGameplayTagContainer& InSkillTags, FName SkillRow, FName DamageType, float RadiusCm,
									 float FullAtSeconds)
{
	const AActor* const Whose = Caster.Get();
	if (!Whose)
	{
		return;
	}
	float Scale = 1.0f;
	const FName Base = MakeItsModel(UCataclysmWeaponMeshes::WornAs(Whose, UCataclysmBuriedWeapon::WeaponBaseFor(InSkillTags), SkillRow), Scale);
	if (!Base.IsNone())
	{
		CataclysmPlayerFigure::KeptAs(*DrawnWeapon, UCataclysmWeaponMeshes::WornKept(Whose, UCataclysmBuriedWeapon::WeaponBaseFor(InSkillTags), SkillRow));
		// WITH ITS POINT IN THE FLOOR before the user, where both hands have driven it, and its hilt leaning back a little.
		const FVector Ahead = Whose->GetActorForwardVector().GetSafeNormal2D();
		FVector Where = GetActorLocation() + Ahead * InTheGroundAheadCm;
		float FloorZ = 0.0f;
		Where.Z = CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Where, FloorZ) ? FloorZ
																						 : Where.Z - Whose->GetSimpleCollisionHalfHeight();
		Where.Z -= InTheGroundDeepCm;
		const FBoxSphereBounds Its = DrawnWeapon->GetStaticMesh()->GetBounds();
		// IT STANDS. Until 2026-12-30 it was laid as a weapon is in a body that stands, 15 degrees below level: a sword flat on the floor behind
		// its user (the film of 2026-12-26).
		DrawnWeapon->SetWorldTransform(
			UCataclysmWeaponMeshes::StandingInTheFloorFor(UCataclysmWeaponMeshes::LoadTable(), Base, Its, Scale, Where, Ahead));
		FCataclysmSkillBodies::HeatAModel(*DrawnWeapon, UCataclysmWeaponMeshes::StrikingPart(UCataclysmWeaponMeshes::LoadTable(), Base, Its),
										  /*Part=*/1.0f, /*White=*/1.0f, DamageType, FullAtSeconds, /*bWholeBlade=*/true);
	}
	LooksFullAtSeconds = FullAtSeconds;
	GlowTheCracks(0.0f);
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = GetActorLocation();
	Place.RadiusCm = RadiusCm;
	Place.Strength = 0.0f;
	Looks = FCataclysmSkillVisuals::BeginStanding(*Whose, SkillRow, DamageType, ECataclysmVisualMoment::Open, Place);
	FCataclysmSkillVisuals::SetStrength(Looks, 0.0f);
}

void ACataclysmPlantedWeapon::GlowTheCracks(float Share) const
{
	const ACataclysmGroundZone* const Patch = Fire.Get();
	if (!IsValid(Patch))
	{
		return;
	}
	for (const TWeakObjectPtr<ACataclysmGroundLook>& Cracks : Patch->LooksUnderIt)
	{
		if (Cracks.IsValid())
		{
			Cracks->GlowAs(Share);
		}
	}
}

FName ACataclysmPlantedWeapon::MakeItsModel(FName Base, float& OutScale)
{
	// A BASE WHOSE MESH DID NOT LOAD IS NOT ASKED AGAIN IN THIS RUN, for the reason
	// `UCataclysmBuriedWeapon::DrawWeaponIn` gives: `MeshFor` warns each time.
	static TSet<FName> BasesWithNoMesh;
	if (Base.IsNone() || BasesWithNoMesh.Contains(Base) || !Anchor)
	{
		return NAME_None;
	}
	UStaticMesh* Mesh = UCataclysmWeaponMeshes::MeshFor(UCataclysmWeaponMeshes::LoadTable(), Base, OutScale);
	if (!Mesh)
	{
		BasesWithNoMesh.Add(Base);
		return NAME_None;
	}
	if (!DrawnWeapon)
	{
		DrawnWeapon = NewObject<UStaticMeshComponent>(this, NAME_None);
		if (!DrawnWeapon)
		{
			return NAME_None;
		}
		// NO COLLISION: a picture of an axe, which the cursor, a shot and a body pass, as a buried one is.
		DrawnWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DrawnWeapon->SetGenerateOverlapEvents(false);
		DrawnWeapon->SetCanEverAffectNavigation(false);
		DrawnWeapon->SetStaticMesh(Mesh);
		DrawnWeapon->SetupAttachment(Anchor);
		DrawnWeapon->RegisterComponent();
	}
	return Base;
}

bool ACataclysmPlantedWeapon::DrawLying(FName Base, const FVector& CameFrom, const float Kept)
{
	float Scale = 1.0f;
	if (MakeItsModel(Base, Scale).IsNone())
	{
		return false;
	}
	CataclysmPlayerFigure::KeptAs(*DrawnWeapon, Kept);
	// LYING FLAT, ITS MESH'S FORWARD AXIS THE WAY IT FLEW. How it lies is a judgement of the building session, made
	// without seeing the mesh; the owner is asked to look.
	FVector Along = GetActorLocation() - CameFrom;
	Along.Z = 0.0f;
	if (!Along.Normalize())
	{
		Along = FVector::ForwardVector;
	}
	DrawnWeapon->SetWorldLocationAndRotation(GetActorLocation(), FRotator(0.0f, Along.Rotation().Yaw, 90.0f));
	DrawnWeapon->SetWorldScale3D(FVector(Scale > 0.0f ? Scale : 1.0f));
	return true;
}

void ACataclysmPlantedWeapon::ComeBack()
{
	UE_LOG(LogCataclysm, Verbose, TEXT("%s's %s came back by itself after %d seconds in the ground."),
		   *GetNameSafe(Caster.Get()), *WeaponType, SecondsStood);

	// DESTROYED, WHICH IS THE WHOLE OF IT, as the Strike's own end takes Buried Fire's sword out: `EndPlay` fills the
	// hands again and gives the weapon's stats back, and `HeldBy` stops finding it, which is what the refused skills ask.
	AActor* const Whose = Caster.Get();
	const FVector Stood = GetActorLocation();
	const FName As = SeenComingBackAs, In = SeenComingBackIn;
	Destroy();
	// AFTER THAT, because what flies back is a copy of what the hand holds.
	if (Whose && !As.IsNone())
	{
		ShowItComeBack(*Whose, As, In, Stood);
	}
}

void ACataclysmPlantedWeapon::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CountTimer);
		World->GetTimerManager().ClearTimer(ReturnTimer);
	}
	FCataclysmSkillVisuals::EndLasting(Looks);

	// THE HANDS ARE FILLED AGAIN WHATEVER ENDED THIS. See the header: a sword
	// destroyed by something the skill never hears about still has to leave the
	// character holding something.
	//
	// THE CASTER IS LET GO OF FIRST, AND THAT ORDER IS REQUIRED RATHER THAN TIDY.
	// Filling the hands goes through `ACataclysmPlayerCharacter::
	// RefreshWeaponMeshes`, which decides what to draw by asking `HeldBy` -- so if
	// this actor were still answering to its caster at that moment it would draw
	// empty hands and nothing would ever fill them again. Clearing the pointer
	// makes the answer no whatever the engine's own view of a dying actor is,
	// which is the half that should not be reasoned about: whether an actor
	// inside `EndPlay` is already skipped by `TActorIterator` is an engine detail
	// and this does not depend on it.
	// NOT CALLED `Owner`. `AActor` has a member of that name and the build
	// refuses a local that hides it, which is the same refusal
	// `ACataclysmPlayerCharacter::RefreshWeaponMeshes` records for `Mesh`.
	AActor* WhoseItWas = Caster.Get();
	Caster.Reset();
	RedrawTheHandsOf(WhoseItWas);

	// AND THE WEAPON'S STATS COME BACK WHATEVER ENDED THIS, for the reason the hands are filled here. Issue #1166.
	// ONLY WHEN THE SWORD ITSELF WAS DESTROYED. A level being torn down or the game quitting also ends this actor,
	// and working a character's stats out in the middle of that would touch things already going.
	if (Reason == EEndPlayReason::Destroyed)
	{
		RefreshTheStatsOf(WhoseItWas);
	}

	Super::EndPlay(Reason);
}

bool ACataclysmPlantedWeapon::LeavesUnarmed(const AActor* Who)
{
	const ACataclysmPlantedWeapon* Sword = HeldBy(Who);
	return Sword && !Sword->bHandedBack;
}

void ACataclysmPlantedWeapon::HandBack()
{
	if (!bHandedBack)
	{
		bHandedBack = true;
		RefreshTheStatsOf(Caster.Get());
	}
}

void ACataclysmPlantedWeapon::RefreshTheStatsOf(AActor* Who) const
{
	if (!IsValid(Who) || Who->IsActorBeingDestroyed())
	{
		return;
	}

	// THE EQUIPMENT COMPONENT'S OWN REFRESH, CALLED DIRECTLY. NOT THROUGH THE CHARACTER'S "equipment changed" ROUTE,
	// which also grants the worn weapon's abilities again -- and that begins by taking them all back, the running
	// skill that holds this sword included. FOUND BY CLASS RATHER THAN BY A CAST TO THE PLAYER, so anything that
	// wears equipment is served.
	UCataclysmEquipmentComponent* Equipment = Who->FindComponentByClass<UCataclysmEquipmentComponent>();
	UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Who);
	if (Equipment && AbilitySystem)
	{
		Equipment->RefreshAttributes(AbilitySystem);
	}
}

void ACataclysmPlantedWeapon::RedrawTheHandsOf(AActor* Who) const
{
	// A CAST RATHER THAN AN INTERFACE, because one class draws held weapons.
	// `ACataclysmPlayerCharacter::RefreshWeaponMeshes` is the only thing in the
	// project that puts a mesh in a hand, and an enemy has no hands to fill --
	// so anything else answering null here is right rather than a gap.
	if (ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(Who))
	{
		Player->RefreshWeaponMeshes();
	}
}
