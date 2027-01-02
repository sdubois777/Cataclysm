// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodyComponent.h"

#include "AbilitySystem/CataclysmBodyRemains.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmSwingTiming.h"
#include "AbilitySystem/CataclysmWarSpearLooks.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"

namespace CataclysmMinionBodyComponentFile
{
	/** Slower than this, a minion stands. */
	constexpr float WalksAboveCmPerSecond = 10.0f;

	/** How far from the moment a clip strikes a blow may land and still be the one it was begun for. */
	constexpr double MeetsTheBlowWithinSeconds = 0.25;

	/** How much further than its reach an enemy may stand when the clip of the next blow begins: both may still move. */
	constexpr float ReachesForCm = 50.0f;

	/** This near the floor a trap has landed: a capsule at rest stands about 2 cm above it. */
	constexpr double LandsWithinCm = 5.0;
}

const FName UCataclysmMinionBodyComponent::WornOnBone(TEXT("pelvis"));
const FName UCataclysmMinionBodyComponent::FlinchesFromBone(TEXT("spine_01"));

UCataclysmMinionBodyComponent::UCataclysmMinionBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

UCataclysmMinionBodyComponent* UCataclysmMinionBodyComponent::MakeOn(AActor& Owner, float Yaw, UPrimitiveComponent* InsteadOf)
{
	UWorld* const World = Owner.GetWorld();
	if (!World || Of(&Owner))
	{
		return nullptr;
	}
	UCataclysmMinionBodyComponent* const Made = NewObject<UCataclysmMinionBodyComponent>(&Owner, NAME_None, RF_Transient);
	Made->RegisterComponent();
	Made->Pose.StandYaw = Yaw;
	Made->Pose.HeadYaw = Yaw;
	Made->Pose.PlacedAt = World->GetTimeSeconds();
	Made->Cone = InsteadOf;
	Made->ShowTheCone(false);
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Made, [Made]() { Made->Dress(); }));
	return Made;
}

void UCataclysmMinionBodyComponent::Give(ACataclysmMinion& Minion, float FacingYaw)
{
	if (UCataclysmMinionBodyComponent* const Made = MakeOn(Minion, FacingYaw, Minion.PlaceholderBody))
	{
		Made->ComesAt = Made->Now() + SecondsUntilItsPlayerStrikes(Minion);
	}
}

float UCataclysmMinionBodyComponent::SecondsUntilItsPlayerStrikes(const ACataclysmMinion& Minion)
{
	// THE CHARACTER KEEPS THE FIGURE OF ITS LAST SWING FOR GOOD, so it counts only while the clip that began last has not moved yet: a machine that a
	// trap, a row or a save places comes at once.
	constexpr float HasNotMovedSeconds = 0.01f;
	const ACataclysmCharacterBase* const Player = Cast<ACataclysmCharacterBase>(Minion.Summoner);
	const UAnimInstance* const Plays = Player && Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* const Began = Plays ? Plays->GetActiveMontageInstance() : nullptr;
	return Began && Began->GetPosition() <= HasNotMovedSeconds ? FMath::Max(0.0f, Player->SecondsUntilTheSwingConnects()) : 0.0f;
}

float UCataclysmMinionBodyComponent::SecondsUntilItComes(const ACataclysmMinion& Minion)
{
	const UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	const FCataclysmMinionBody* const Row = Shown ? Shown->Choose() : nullptr;
	const float Blow = Row && Row->bComesWithTheBlow ? static_cast<float>(Shown->ComesAt - Shown->Now()) : 0.0f;
	// AS `Dress` PLACES IT: with the blow, and by its own share later.
	return Blow > 0.0f ? Blow + Row->ComesWithinSeconds * Shown->OwnShare() : 0.0f;
}

void UCataclysmMinionBodyComponent::IsThereByNow()
{
	Pose.PlacedAt = FMath::Min(Pose.PlacedAt, Now());
	if (IsDragged())
	{
		IsDraggedNoMore();
	}
	Pose.FoldsAt = Pose.OpensAgainAt = FCataclysmBodyPose::Never;
}

void UCataclysmMinionBodyComponent::GiveTo(AActor& Owner, FName SkillRow, const TCHAR* TypeName, const FVector& FootAt, float Yaw,
										   UPrimitiveComponent* InsteadOf, float GroundCm)
{
	if (UCataclysmMinionBodyComponent* const Made = MakeOn(Owner, Yaw, InsteadOf))
	{
		Made->GivenSkillRow = SkillRow;
		Made->GivenTypeName = FName(TypeName);
		Made->GivenFootAt = FootAt;
		Made->GivenGroundCm = GroundCm;
	}
}

UCataclysmMinionBodyComponent* UCataclysmMinionBodyComponent::Of(const AActor* Owner)
{
	return Owner ? Owner->FindComponentByClass<UCataclysmMinionBodyComponent>() : nullptr;
}

void UCataclysmMinionBodyComponent::Armed(const ACataclysmMinion& Minion, bool bArmed)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	// A TRAP MAY BE ARMED AGAIN IN THE MOMENT IT WENT OFF, without having been said to be unarmed between the two.
	if (!Shown || (Shown->Pose.bArmed == bArmed && (!bArmed || Shown->Pose.WentOffAt == FCataclysmBodyPose::Never)))
	{
		return;
	}
	Shown->Pose.bArmed = bArmed;
	Shown->Pose.ArmedChangedAt = Shown->Now();
	if (bArmed && Shown->Pose.WentOffAt != FCataclysmBodyPose::Never)
	{
		// A TRAP THAT IS KEPT AND ARMED AGAIN.
		Shown->IsBack();
	}
	Shown->ShowTheChange();
	if (bArmed)
	{
		FCataclysmWarSpearLooks::TrapIsArmed(Minion);
	}
}

void UCataclysmMinionBodyComponent::Strikes(const ACataclysmMinion& Minion, const AActor* Target)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (!Shown || !Shown->Body || Shown->bEnded)
	{
		return;
	}
	if (Shown->Skeletal)
	{
		Shown->StrikeWithAClip(Target);
	}
	else
	{
		Shown->StrikeWithParts(Target);
	}
}

bool UCataclysmMinionBodyComponent::Flinches(const ACataclysmMinion& Minion)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (!Shown || !Shown->Body || !Shown->Skeletal || Shown->bEnded || Shown->Now() - Shown->FlinchedAt < FlinchesEverySeconds
		|| UCataclysmSkillEffects::IsDead(&Minion) || UCataclysmSkillEffects::CannotAct(&Minion)
		// IT RISES OR IT STRIKES: both are the only one-shots a minion plays.
		|| UCataclysmCreatureAnimInstance::PlaysAOneShot(Shown->Skeletal))
	{
		return false;
	}
	if (UCataclysmCreatureAnimInstance::JoltOver(Shown->Skeletal, Shown->Clip(Shown->Body->Clips.Flinches), FlinchesFromBone) <= 0.0f)
	{
		return false;
	}
	Shown->FlinchedAt = Shown->Now();
	return true;
}

void UCataclysmMinionBodyComponent::Throws(const ACataclysmMinion& Minion, ACataclysmProjectile& Bolt, float WayCm)
{
	// ON ITS LINE AFTER THIS MUCH FLIGHT, so that it meets even an enemy close by where it strikes.
	constexpr float OnItsLineWithinCm = 250.0f;
	const UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (Shown && Shown->Body && Shown->Skeletal && !Shown->bEnded && !Shown->Body->ThrowsFrom.IsZero())
	{
		const FRotator Looks(0.0f, Minion.GetActorRotation().Yaw, 0.0f);
		Bolt.IsDrawnFrom(Shown->Foot() + Looks.RotateVector(Shown->Body->ThrowsFrom), OnItsLineWithinCm);
	}
	if (!Shown || !Shown->Stand || Shown->bEnded)
	{
		return;
	}
	// EACH BOLT OF A FAN IS THE ONE THAT LAY IN ITS OWN GROOVE; one more than there are grooves leaves from the first.
	TArray<int32, TInlineAllocator<5>> Shots;
	for (int32 Index = 0; Index < Shown->Body->Parts.Num(); ++Index)
	{
		if (Shown->Body->Parts[Index].IsAShot())
		{
			Shots.Add(Index);
		}
	}
	const int32 Number = Minion.BoltsOfTheLastShot.Num() - 1;
	const int32 Ready = Shots.IsEmpty() ? INDEX_NONE : Shots[Shots.IsValidIndex(Number) ? Number : 0];
	UStaticMesh* const Model = Ready == INDEX_NONE ? nullptr : FCataclysmReadyAssets::Get<UStaticMesh>(Shown->Body->Parts[Ready].Mesh);
	if (!Model)
	{
		return;
	}
	// AS LONG AS IT LAY THERE, its middle on the line it flies. ONE THAT IS TOO THIN TO BE SEEN IN THE AIR flies as a thicker one of the same length.
	const FVector Middle = Model->GetBounds().Origin;
	UStaticMesh* const Thicker = Shown->Body->ShotFliesAs ? FCataclysmReadyAssets::Get<UStaticMesh>(Shown->Body->ShotFliesAs) : nullptr;
	UStaticMesh* const Flies = Thicker ? Thicker : Model;
	for (UNiagaraComponent* const Glow : TInlineComponentArray<UNiagaraComponent*>(&Bolt))
	{
		Glow->DestroyComponent();
	}
	Bolt.DrawAsAThrownWeapon(Flies, FTransform(-Flies->GetBounds().Origin));
	// WHERE IT LAY A MOMENT AGO, the head already turned to the enemy. By now the part itself counts as shot.
	FCataclysmBodyPose Before = Shown->Pose;
	Before.PlacedAt = Before.ShotIsBackAt = Before.StruckAt = FCataclysmBodyPose::Never;
	const FTransform Lay = Before.PlaceOf(*Shown->Body, Ready, Shown->Now()) * Shown->Stand->GetComponentTransform();
	const FVector Leaves = Lay.TransformPosition(Middle);
	Bolt.IsDrawnFrom(Leaves, OnItsLineWithinCm);
	// AND WHAT ITS FLIGHT LEAVES ALONG ITS WAY, for a skill with such a look: the Ballista's bolt tears up a line of dust under it.
	const AActor* const Player = Minion.Summoner.Get();
	const FName SkillRow(Shown->Body->SkillRow);
	if (Player && WayCm > 0.0f && FCataclysmSkillVisuals::HasFor(SkillRow, ECataclysmVisualMoment::BoltFlies))
	{
		FCataclysmVisualPlace Way;
		Way.At = Leaves;
		Way.Toward = Leaves + Bolt.TravelDirection().GetSafeNormal2D() * WayCm;
		Way.bFromADevice = true;
		Way.Seconds = Minion.BoltSpeedCmPerSecond > 0.0f ? WayCm / Minion.BoltSpeedCmPerSecond : 0.0f;
		FCataclysmSkillVisuals::Play(Player, SkillRow, ECataclysmVisualMoment::BoltFlies, FName(TEXT("War")), Way);
	}
}

void UCataclysmMinionBodyComponent::BlowLanded(const ACataclysmMinion& Minion, AActor& Target)
{
	const UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	const AActor* const Player = Minion.Summoner.Get();
	if (!Shown || !Shown->Body || !Shown->Body->bShowsItsHits || !Player)
	{
		return;
	}
	const FName SkillRow(Shown->Body->SkillRow);
	const FName War(TEXT("War"));
	const FVector From = Minion.GetActorLocation();
	FCataclysmVisualPlace Place;
	Place.At = Target.GetActorLocation();
	Place.Toward = Place.At + FVector(Place.At.X - From.X, Place.At.Y - From.Y, 0.0).GetSafeNormal() * 100.0;
	Place.Body = &Target;
	Place.bFromADevice = true;
	// ON ITS SKIN, on the side the machine stands (`FCataclysmVisualPlace::StruckFrom`), and not in the middle of the body.
	Place.StruckFrom = From;
	FCataclysmSkillVisuals::Play(Player, SkillRow, ECataclysmVisualMoment::Hit, War, Place);
	if (UCataclysmSkillEffects::IsPinned(&Target) && !UCataclysmSkillEffects::IsDead(&Target))
	{
		const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
		FCataclysmSkillVisuals::BeginWound(*Player, Target, SkillRow, War, From, MakeArrayView(&Pin, 1), ECataclysmVisualMoment::Pinned,
										   /*AtMostSeconds=*/0.0f, /*LaidSeconds=*/0.0f, /*bFromADevice=*/true);
	}
}

void UCataclysmMinionBodyComponent::GoesOff(const ACataclysmMinion& Minion, const AActor* Enemy)
{
	// THE IRON TIPS THAT WAIT ROUND AN IMPALER come up whole in the same moment as its five stakes.
	FCataclysmWarSpearLooks::TrapGoesOff(Minion, Minion.NextSetOffIsSeenLaterSeconds);
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (!Shown)
	{
		return;
	}
	FCataclysmBodyPose& Pose = Shown->Pose;
	Shown->IsThereByNow();
	Pose.WentOffAt = Shown->Now() + Minion.NextSetOffIsSeenLaterSeconds;
	// ONE THAT STRIKES EACH ENEMY IS NOT USED UP BY THIS ONE (`TriggerSkillTrap`), and nobody arms it again.
	Pose.bStays = Enemy && Minion.SkillTrapStrikesEachEnemyOnce();
	if (Pose.bStays)
	{
		Shown->GetWorld()->GetTimerManager().SetTimer(Shown->LiveAgain, Shown, &UCataclysmMinionBodyComponent::IsBack,
													  LiveAgainSeconds, /*bLoop=*/false);
	}
	Pose.HeadYawBefore = Pose.HeadYaw;
	Pose.EnemyAt = FVector::ZeroVector;
	if (Enemy)
	{
		const FVector Toward = Enemy->GetActorLocation() - Shown->Foot();
		Pose.EnemyAt = FRotator(0.0f, Pose.StandYaw, 0.0f).UnrotateVector(FVector(Toward.X, Toward.Y, 0.0f));
		if (Shown->Body && Shown->Body->bHeadWhipsRound)
		{
			Pose.HeadYaw = static_cast<float>(Toward.Rotation().Yaw);
		}
	}
	Shown->ShowTheChange();
}

void UCataclysmMinionBodyComponent::Ends(const ACataclysmMinion& Minion, ECataclysmBodyEnd How)
{
	if (UCataclysmMinionBodyComponent* const Shown = Of(&Minion))
	{
		Shown->End(How);
	}
}

void UCataclysmMinionBodyComponent::StandsAlready(const ACataclysmMinion& Minion)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (!Shown)
	{
		return;
	}
	Shown->Pose.PlacedAt = FCataclysmBodyPose::Never;
	Shown->Pose.ArmedChangedAt = FCataclysmBodyPose::Never;
	Shown->Pose.StandYaw = static_cast<float>(Minion.GetActorRotation().Yaw);
	Shown->Pose.HeadYaw = Shown->Pose.StandYaw;
}

void UCataclysmMinionBodyComponent::LooksAsPlacedBy(const ACataclysmMinion& Minion, FName SkillRow)
{
	if (UCataclysmMinionBodyComponent* const Shown = Of(&Minion))
	{
		Shown->GivenSkillRow = SkillRow;
	}
}

void UCataclysmMinionBodyComponent::Holds(const ACataclysmMinion& Minion, const FCataclysmWeaponSkill& Skill)
{
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	if (!Shown || !Shown->Stand || Shown->bEnded)
	{
		return;
	}
	const FName DamageType = UCataclysmDamageCalculation::DamageTypeFromTags(Skill.Tags);
	if (DamageType.IsNone() || DamageType == Shown->LightOf)
	{
		return;
	}
	Shown->LightOf = DamageType;
	Shown->bChanges = true;
	Shown->Asks = 0;
	Shown->Dress();
}

void UCataclysmMinionBodyComponent::TakeOffTheParts()
{
	for (UStaticMeshComponent* const Part : Parts)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	Parts.Reset();
	if (Stand)
	{
		Stand->DestroyComponent();
		Stand = nullptr;
	}
}

void UCataclysmMinionBodyComponent::IsBack()
{
	GetWorld()->GetTimerManager().ClearTimer(LiveAgain);
	if (Body)
	{
		Pose.IsBack(*Body, Now());
	}
	else
	{
		Pose.WentOffAt = FCataclysmBodyPose::Never;
	}
	ShowTheChange();
}

const FCataclysmMinionBody* UCataclysmMinionBodyComponent::Choose() const
{
	const ACataclysmMinion* const Owner = Minion();
	return Owner ? FCataclysmMinionBodies::For(*Owner, GivenSkillRow)
				 : FCataclysmMinionBodies::Find(GivenSkillRow, GivenTypeName.ToString(), NAME_None);
}

void UCataclysmMinionBodyComponent::Dress()
{
	const AActor* const Owner = GetOwner();
	if (!Owner || (Body && !bChanges) || bEnded)
	{
		return;
	}
	const FCataclysmMinionBody* const Row = Choose();
	bool bAllHere = Row != nullptr;
	if (Row)
	{
		// EVERY FILE IS ASKED FOR, also after one is missing, so that they load together.
		for (const FString& File : FCataclysmMinionBodies::FilesOf(*Row))
		{
			bAllHere &= FCataclysmReadyAssets::Find(*File) != nullptr;
		}
	}
	if (!bAllHere)
	{
		// ONE THAT CHANGES STANDS AND MOVES AS IT IS UNTIL EVERY FILE OF THE NEW BODY IS HERE, and for good when one never comes.
		ShowTheCone(!Body);
		if (!Row || ++Asks >= AsksAtMost)
		{
			bChanges = false;
			if (!Body)
			{
				DestroyComponent();
			}
			return;
		}
		GetWorld()->GetTimerManager().SetTimer(AskAgain, this, &UCataclysmMinionBodyComponent::Dress, AskAgainSeconds,
											   /*bLoop=*/false);
		return;
	}

	if (Body)
	{
		TakeOffTheParts();
		// IT STANDS THERE ALREADY, and does not unfold a second time.
		Pose.PlacedAt = FCataclysmBodyPose::Never;
	}
	else if (Row->bComesWithTheBlow && Pose.PlacedAt != FCataclysmBodyPose::Never && Pose.StruckAt == FCataclysmBodyPose::Never
			 && Pose.WentOffAt == FCataclysmBodyPose::Never)
	{
		Pose.PlacedAt = FMath::Max(Pose.PlacedAt, ComesAt);
		if (const ACataclysmMinion* const Placed = Minion())
		{
			Pose.PlacedAt += Row->ComesWithinSeconds * OwnShare();
			bWillBreakTheFloor = Row->BreaksTheFloorCm > 0.0f && !Placed->IsWorn();
		}
	}
	bChanges = false;
	Body = Row;
	ShowTheCone(false);
	if (Body->Skeletal && Minion())
	{
		MakeSkeletal();
	}
	else
	{
		ReadHowItIsPlaced();
		MakeParts();
	}
	// ONLY A BODY THAT TURNS, WALKS OR FALLS LISTENS.
	if (Minion() && !Moving.IsValid() && (Skeletal || Body->Head() || FloorZ))
	{
		if (USceneComponent* const Root = Owner->GetRootComponent())
		{
			Moving = Root->TransformUpdated.AddUObject(this, &UCataclysmMinionBodyComponent::OnMoved);
		}
	}
}

void UCataclysmMinionBodyComponent::ReadHowItIsPlaced()
{
	const ACataclysmMinion* const Owner = Minion();
	if (!Owner || !Owner->IsTrap())
	{
		return;
	}
	if (Owner->IsSkillTrap() && (Owner->IsAWire() || !Owner->SkillTrapFacing.IsNearlyZero()))
	{
		// AS THE TRAP ITSELF POINTS, so that the wire that is seen lies where the wire that is stepped on does
		// (`ACataclysmMinion::WireEnds`), also after a save.
		Pose.StandYaw = static_cast<float>(Owner->SkillTrapFacing.Rotation().Yaw);
		Pose.HeadYaw = Pose.StandYaw;
	}
	if (Owner->IsAWire() && Body->WireHalfCm > 0.0f)
	{
		Pose.WireLength = ACataclysmMinion::SkillTrapTriggerRadiusCmFor(Owner->Summoner.Get(), Owner->TypeTags,
																		 Owner->SkillTrapBaseTriggerRadiusCm())
			/ Body->WireHalfCm;
	}
	float Surface = 0.0f;
	if (!Owner->IsWorn() && CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Owner->GetActorLocation(), Surface))
	{
		FloorZ = Surface;
	}
}

FVector UCataclysmMinionBodyComponent::StandsAt()
{
	FVector At = Foot();
	if (FloorZ)
	{
		const bool bNearIt = FMath::Abs(At.Z - *FloorZ) <= CataclysmMinionBodyComponentFile::LandsWithinCm;
		bLanded |= bNearIt;
		At.Z = !bLanded || bNearIt ? *FloorZ : At.Z;
	}
	return At;
}

bool UCataclysmMinionBodyComponent::HangOnItsWearer()
{
	const ACataclysmMinion* const Worn = Minion();
	const ACharacter* const Wearer = Worn && Worn->IsWorn() ? Cast<ACharacter>(Worn->WornBy.Get()) : nullptr;
	if (!Wearer || !Wearer->GetMesh())
	{
		return false;
	}
	USkeletalMeshComponent* const Figure = Wearer->GetMesh();
	const FVector Right = Wearer->GetActorRightVector();
	const FVector Hips = Figure->DoesSocketExist(WornOnBone) ? Figure->GetSocketLocation(WornOnBone) : Wearer->GetActorLocation();
	// ITS FOOT AGAINST THE HIP, and it goes with the hips from now on.
	Stand->SetUsingAbsoluteRotation(false);
	Stand->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(Right, Wearer->GetActorForwardVector()).ToQuat(),
										Hips + Right * WornBesideCm, FVector(WornSize)));
	Stand->AttachToComponent(Figure, FAttachmentTransformRules::KeepWorldTransform, WornOnBone);
	return true;
}

void UCataclysmMinionBodyComponent::MakeParts()
{
	AActor* const Owner = GetOwner();
	Stand = NewObject<USceneComponent>(Owner, NAME_None, RF_Transient);
	Stand->SetupAttachment(Owner->GetRootComponent());
	// THE MINION TURNS TO ITS ENEMY WITH ALL OF ITSELF; a machine's stand stays as it was put, and its head turns.
	Stand->SetUsingAbsoluteRotation(true);
	// NOR DOES A TRAP'S FALL WITH IT (`FloorZ`).
	Stand->SetUsingAbsoluteLocation(FloorZ.IsSet());
	Stand->RegisterComponent();
	if (!HangOnItsWearer())
	{
		Stand->SetWorldLocationAndRotation(StandsAt(), FRotator(0.0f, Pose.StandYaw, 0.0f));
	}

	LightOf = Minion() ? FCataclysmMinionBodies::DamageTypeInside(*Minion()) : NAME_None;
	for (const FCataclysmBodyPart& Part : Body->Parts)
	{
		Parts.Add(FCataclysmMinionBodies::MakePart(*Owner, *Stand, Part, LightOf));
	}
	ShowTheChange();
}

void UCataclysmMinionBodyComponent::MakeSkeletal()
{
	ACataclysmMinion* const Owner = Minion();
	// THE CHARACTER'S OWN MESH COMPONENT, empty until now, so that what is laid on a body finds this one.
	Skeletal = Owner->GetMesh();
	Skeletal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Skeletal->SetGenerateOverlapEvents(false);
	Skeletal->SetRelativeLocationAndRotation(
		FVector(0.0f, 0.0f, -Owner->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), Body->SkeletalTurned);
	Skeletal->SetRelativeScale3D(FVector(Body->SkeletalSize));
	Skeletal->SetSkeletalMeshAsset(FCataclysmReadyAssets::Get<USkeletalMesh>(Body->Skeletal));
	FCataclysmMinionBodies::TellTheMaterials(*Skeletal, FCataclysmMinionBodies::SeedNumber, OwnShare());
	FCataclysmMinionBodies::TellTheMaterials(*Skeletal, FCataclysmMinionBodies::ServedNumber, 1.0f);
	// NO POSE IS WORKED OUT THAT NOBODY SEES, and one far away less often.
	Skeletal->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Skeletal->bEnableUpdateRateOptimizations = true;
	if (UCataclysmCreatureAnimInstance* const Plays = UCataclysmCreatureAnimInstance::UseOn(Skeletal))
	{
		// A CLIP NEVER MOVES THE MINION: where it goes is its brain's.
		Plays->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}
	UCataclysmCreatureAnimInstance::LetTheHandKeepItsWeapon(Skeletal);
	PlayWhatItDoes();
	UAnimSequence* const Rises = Clip(Body->Clips.Rises);
	if (Rises && Pose.PlacedAt != FCataclysmBodyPose::Never)
	{
		const bool bRaised = Owner->RisenAtSeconds >= 0.0f && Body->Clips.RaisedRisesInSeconds > 0.0f;
		UCataclysmCreatureAnimInstance::PlayOneShot(
			Skeletal, Rises, bRaised ? Rises->GetPlayLength() / Body->Clips.RaisedRisesInSeconds : 1.0f, /*BlendInSeconds=*/0.0f);
	}
	UCataclysmCreatureAnimInstance::ShowTheFirstMoment(Skeletal);
}

void UCataclysmMinionBodyComponent::PlayWhatItDoes()
{
	UAnimSequence* const Loop = Clip(bWalks ? Body->Clips.Walks : Body->Clips.Waits);
	UCataclysmCreatureAnimInstance::PlayLoop(Skeletal, Loop, /*bLooping=*/true, /*PlayRate=*/1.0f,
											 Loop ? OwnShare() * Loop->GetPlayLength() : 0.0f);
}

float UCataclysmMinionBodyComponent::OwnShare() const
{
	return static_cast<float>(FMath::Frac(static_cast<double>(Minion()->SpawnOrder) * 0.6180339887498949));
}

void UCataclysmMinionBodyComponent::End(ECataclysmBodyEnd How)
{
	if (!Body || bEnded)
	{
		return;
	}
	bEnded = true;
	IsThereByNow();
	// EVERY BLAST SETS `bGoingOff`, whatever brought it about.
	if (Minion() && Minion()->bGoingOff)
	{
		How = ECataclysmBodyEnd::Explodes;
	}
	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(Stepping);
		World->GetTimerManager().ClearTimer(NextStrike);
		World->GetTimerManager().ClearTimer(LiveAgain);
	}
	SetComponentTickEnabled(false);
	ShowNow();
	ACataclysmBodyRemains::TakeOver(*this, How);
	if (Stand)
	{
		Stand->SetVisibility(false, /*bPropagateToChildren=*/true);
	}
	if (Skeletal)
	{
		Skeletal->SetVisibility(false, /*bPropagateToChildren=*/true);
	}
}

void UCataclysmMinionBodyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const AActor* const Owner = GetOwner();
	if (Owner && Owner->GetRootComponent())
	{
		Owner->GetRootComponent()->TransformUpdated.Remove(Moving);
	}
	if (Owner && EndPlayReason == EEndPlayReason::Destroyed && GetWorld() && !GetWorld()->bIsTearingDown)
	{
		// A TRAP THAT GOES OFF FOR THE LAST TIME IS DESTROYED IN THE SAME MOMENT. Any other destruction of a minion is a
		// clearing away. What is no minion says nothing as its time runs out: it is told by the time it has left.
		const ACataclysmMinion* const Each = Minion();
		if (Each && (Each->bGoingOff || Pose.WentOffAt >= Now()))
		{
			End(ECataclysmBodyEnd::SetOff);
		}
		else if (!Each && Body && Owner->GetLifeSpan() <= UE_KINDA_SMALL_NUMBER)
		{
			// WHAT ITS PARTS DO WHEN A TRAP GOES OFF, the parts of what is no trap do at its end.
			const bool bDoesSomething = Body->Parts.ContainsByPredicate(
				[](const FCataclysmBodyPart& Part) { return Part.SetOff != ECataclysmBodyPartSetOff::Stays; });
			Pose.WentOffAt = bDoesSomething ? Now() : Pose.WentOffAt;
			End(bDoesSomething ? ECataclysmBodyEnd::SetOff : ECataclysmBodyEnd::Expired);
		}
	}
	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	Super::EndPlay(EndPlayReason);
}

// ==========================================================================
// Parts
// ==========================================================================

void UCataclysmMinionBodyComponent::BreakTheFloor()
{
	bWillBreakTheFloor = false;
	const ACataclysmMinion* const Owner = Minion();
	if (!Owner || !Stand)
	{
		return;
	}
	// AS HIGH OVER THE FLOOR as every effect of a skill begins, and turned another way for each, so that no two bursts are the same.
	constexpr double OverTheFloorCm = 96.0;
	FCataclysmVisualPlace Place;
	Place.At = Stand->GetComponentLocation() + FVector(0.0, 0.0, OverTheFloorCm);
	Place.Toward = Place.At + FRotator(0.0f, Pose.StandYaw + 360.0f * OwnShare(), 0.0f).Vector() * 100.0;
	Place.RadiusCm = Body->BreaksTheFloorCm;
	FCataclysmSkillVisuals::Play(Owner->Summoner.Get(), FName(Body->SkillRow), ECataclysmVisualMoment::Ground, FName(TEXT("War")), Place);
}

void UCataclysmMinionBodyComponent::IsPulledHere(const ACataclysmMinion& Minion, const FVector& StoodAt)
{
	// THE ROPE IS TAUT FIRST, and the machine folds; THEN IT SLIDES, a tenth of a second and a fortieth more for each metre. Until 2026-12-30 it slid at
	// once and for 0.3 seconds at most, and in the films it was "at its new place within one picture".
	constexpr float ForACm = 0.00025f, AtMostSeconds = 0.35f, TooNearCm = 60.0f;
	UCataclysmMinionBodyComponent* const Shown = Of(&Minion);
	const FVector Way = Minion.GetActorLocation() - StoodAt;
	if (!Shown || !Shown->Stand || !Shown->Body || !Shown->Body->bIsDraggedWhenMoved || Shown->bEnded || Way.Size2D() < TooNearCm)
	{
		return;
	}
	// FROM WHERE IT IS SEEN, which is on its way when the key is pressed again within a drag: THE FIRST DRAG ENDS WHERE THE MACHINE STANDS and the second
	// begins there. Its stand hangs on it and has gone along with it, so it is taken back by the way the machine went. Until the readers of 2026-12-30
	// the first drag was ended at its goal, and the machine jumped there before it was dragged on.
	const FVector SeenAt = Shown->Stand->GetComponentLocation() - Way;
	Shown->IsThereByNow();
	Shown->StandBelongs = Shown->Stand->GetRelativeLocation();
	const FVector Goal = Shown->Stand->GetComponentLocation();
	Shown->DraggedFrom = SeenAt;
	Shown->DraggedAt = Shown->Pose.FoldsAt = Shown->Now();
	Shown->DraggedForSeconds = FMath::Min(FCataclysmBodyPose::FoldsInSeconds + ForACm * static_cast<float>(FVector::Dist2D(SeenAt, Goal)), AtMostSeconds);
	Shown->Pose.OpensAgainAt = Shown->DraggedAt + RopeIsTautSeconds + Shown->DraggedForSeconds;
	Shown->ShowTheChange();
	FCataclysmWarSpearLooks::IsHauled(Minion, FName(Shown->Body->SkillRow), SeenAt, Goal, RopeIsTautSeconds, Shown->DraggedForSeconds);
}

void UCataclysmMinionBodyComponent::PutWhereItIsDragged()
{
	// NOT YET, while the rope is only taut.
	const float Along = FMath::Clamp((static_cast<float>(Now() - DraggedAt) - RopeIsTautSeconds) / FMath::Max(DraggedForSeconds, UE_KINDA_SMALL_NUMBER), 0.0f, 1.0f);
	if (Along >= 1.0f)
	{
		IsDraggedNoMore();
		if (Body->BreaksTheFloorCm > 0.0f)
		{
			// THE FLOOR BREAKS WHERE IT ARRIVES, and that is all: no spear came down for it (`ArrivesByADrag`).
			bArrivesByADrag = true;
			BreakTheFloor();
			bArrivesByADrag = false;
		}
		return;
	}
	const FVector There = GetOwner()->GetActorTransform().TransformPosition(StandBelongs);
	// WITH A JERK, and it slows as it comes.
	Stand->SetWorldLocation(FMath::Lerp(DraggedFrom, There, FMath::InterpEaseOut(0.0f, 1.0f, Along, 1.7f)));
}

void UCataclysmMinionBodyComponent::IsDraggedNoMore()
{
	DraggedAt = FCataclysmBodyPose::Never;
	if (Stand)
	{
		Stand->SetRelativeLocation(StandBelongs);
	}
}

FTransform UCataclysmMinionBodyComponent::PartPlaceNow(int32 Index) const
{
	const FTransform Place = Pose.PlaceOf(*Body, Index, Now());
	const float MadeForCm = Body->Parts[Index].MadeForGroundCm;
	// WHAT IS MARKED IS WHAT IS STRUCK: outward from where it stands, and larger by as much.
	return MadeForCm > 0.0f && GivenGroundCm > 0.0f ? Place * FTransform(FQuat::Identity, FVector::ZeroVector, FVector(GivenGroundCm / MadeForCm)) : Place;
}

void UCataclysmMinionBodyComponent::ShowNow()
{
	if (IsDragged() && Stand && Body)
	{
		PutWhereItIsDragged();
	}
	if (bWillBreakTheFloor && Now() >= Pose.PlacedAt)
	{
		BreakTheFloor();
	}
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (UStaticMeshComponent* const Part = Parts[Index])
		{
			Part->SetRelativeTransform(PartPlaceNow(Index));
			Part->SetVisibility(PartIsSeenNow(Index));
		}
	}
}

void UCataclysmMinionBodyComponent::ShowTheChange()
{
	if (Stand && !bEnded)
	{
		ShowNow();
		SetComponentTickEnabled(IsDragged() || Pose.Moves(*Body, Now()));
	}
}

void UCataclysmMinionBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType,
												  FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	// THE FRAME THAT FINDS NOTHING MOVING puts every part where it comes to rest, and is the last.
	ShowTheChange();
}

void UCataclysmMinionBodyComponent::StrikeWithParts(const AActor* Target)
{
	// ONE THAT IS DRAGGED SLIDES ON, folded: the rules have it at its new place from the press and it may shoot from there, but a shot that ended the
	// drag put it there within one picture, with its rope and its dust still on the way (up to one in four with an enemy in reach).
	if (!IsDragged())
	{
		IsThereByNow();
	}
	Pose.StruckAt = Now();
	if (Target)
	{
		// A SHOT LEAVES TOWARD ITS ENEMY, however far the head had come.
		Pose.HeadYaw = static_cast<float>((Target->GetActorLocation() - GetOwner()->GetActorLocation()).Rotation().Yaw);
	}
	if (Body->Parts.ContainsByPredicate([](const FCataclysmBodyPart& Each) { return Each.IsAShot(); }))
	{
		const float Until = FMath::Max(UE_KINDA_SMALL_NUMBER, SecondsBetweenStrikes(Target) - FCataclysmBodyPose::LoadsInSeconds);
		Pose.ShotIsBackAt = Pose.StruckAt + Until;
		GetWorld()->GetTimerManager().SetTimer(NextStrike, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			// THE TIMER SAYS WHEN. Its clock and the world's may differ by a hair.
			Pose.ShotIsBackAt = FMath::Min(Pose.ShotIsBackAt, Now());
			ShowTheChange();
		}), Until, /*bLoop=*/false);
	}
	ShowTheChange();
}

// ==========================================================================
// Turning and walking
// ==========================================================================

void UCataclysmMinionBodyComponent::OnMoved(USceneComponent*, EUpdateTransformFlags, ETeleportType)
{
	UWorld* const World = GetWorld();
	if (!World || bEnded || !Body)
	{
		return;
	}
	if (FloorZ && Stand)
	{
		Stand->SetWorldLocation(StandsAt());
	}
	if (World->GetTimerManager().IsTimerActive(Stepping) || !HasMoreToStep())
	{
		return;
	}
	Step();
	World->GetTimerManager().SetTimer(Stepping, this, &UCataclysmMinionBodyComponent::Step, StepSeconds, /*bLoop=*/true);
}

TOptional<float> UCataclysmMinionBodyComponent::WantedHeadYaw() const
{
	// ONLY ONCE ITS BRAIN HAS FACED SOMETHING (`ACataclysmEnemyController::FaceTarget`): until then its controller looks
	// north because nobody told it anything.
	const ACataclysmMinion* const Owner = Minion();
	const UCharacterMovementComponent* const Movement = Owner ? Owner->GetCharacterMovement() : nullptr;
	const AController* const Brain = Owner ? Owner->GetController() : nullptr;
	return Movement && Brain && Movement->bUseControllerDesiredRotation
		? TOptional<float>(static_cast<float>(Brain->GetControlRotation().Yaw))
		: TOptional<float>();
}

bool UCataclysmMinionBodyComponent::HasMoreToStep() const
{
	if (Skeletal)
	{
		return bWalks || Minion()->GetVelocity().Size2D() > CataclysmMinionBodyComponentFile::WalksAboveCmPerSecond;
	}
	const TOptional<float> Wanted = Body->Head() ? WantedHeadYaw() : TOptional<float>();
	return Wanted && FMath::Abs(FMath::FindDeltaAngleDegrees(Pose.HeadYaw, *Wanted)) > 1.0f;
}

void UCataclysmMinionBodyComponent::Step()
{
	if (Skeletal)
	{
		const float Pace = static_cast<float>(Minion()->GetVelocity().Size2D());
		const bool bNow = Pace > CataclysmMinionBodyComponentFile::WalksAboveCmPerSecond;
		if (bNow != bWalks)
		{
			bWalks = bNow;
			PlayWhatItDoes();
		}
		if (bWalks && Body->Clips.WalkMadeCmPerSecond > 0.0f)
		{
			UCataclysmCreatureAnimInstance::SetLoopPlayRate(Skeletal, Pace / Body->Clips.WalkMadeCmPerSecond);
		}
	}
	else if (const TOptional<float> Wanted = WantedHeadYaw())
	{
		Pose.HeadYaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(Pose.HeadYaw, *Wanted), -HeadStepDegrees, HeadStepDegrees);
		ShowNow();
	}
	if (!HasMoreToStep())
	{
		GetWorld()->GetTimerManager().ClearTimer(Stepping);
	}
}

// ==========================================================================
// Striking with a clip
// ==========================================================================

UAnimSequence* UCataclysmMinionBodyComponent::Clip(const TCHAR* Path) const
{
	return FCataclysmReadyAssets::Get<UAnimSequence>(Path);
}

float UCataclysmMinionBodyComponent::SecondsBetweenStrikes(const AActor* Target) const
{
	const ACataclysmMinion* const Owner = Minion();
	return Owner->SecondsBetweenAttacks() * UCataclysmCommand::AttackIntervalScaleFor(Owner, Target);
}

void UCataclysmMinionBodyComponent::HowItSwings(const UAnimSequence& Swing, const AActor* Target, float& OutRate,
												float& OutStrikeSeconds) const
{
	const float Between = SecondsBetweenStrikes(Target);
	OutRate = Between > 0.0f ? FMath::Max(1.0f, Swing.GetPlayLength() / Between) : 1.0f;
	const float Marked = UCataclysmSwingTiming::MarkedStrikeSeconds(&Swing);
	OutStrikeSeconds = Marked >= 0.0f ? Marked : Swing.GetPlayLength() * UCataclysmSwingTiming::UnmarkedStrikeFraction;
}

void UCataclysmMinionBodyComponent::StrikeWithAClip(const AActor* Target)
{
	UAnimSequence* const Swing = Clip(Body->Clips.Strikes);
	if (!Swing)
	{
		return;
	}
	const double Time = Now();
	float Rate = 1.0f;
	float Strike = 0.0f;
	HowItSwings(*Swing, Target, Rate, Strike);
	if (FMath::Abs(Time - ClipStrikesAt) > CataclysmMinionBodyComponentFile::MeetsTheBlowWithinSeconds)
	{
		UCataclysmCreatureAnimInstance::StopJolt(Skeletal);
		// NOBODY KNEW OF THIS BLOW BEFORE IT LANDED: the first one, or one its commander's skill called for.
		UCataclysmCreatureAnimInstance::PlayOneShot(Skeletal, Swing, Rate, FirstStrikeBlendSeconds,
													UCataclysmCreatureAnimInstance::DefaultBlendSeconds, Strike,
													/*bThenItsBeginning=*/false);
		ClipStrikesAt = Time;
	}
	const float Ahead = SecondsBetweenStrikes(Target) - Strike / Rate;
	if (Ahead > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(
			NextStrike,
			FTimerDelegate::CreateWeakLambda(this, [this, At = TWeakObjectPtr<const AActor>(Target)]() { BeginTheNextStrike(At); }),
			Ahead, /*bLoop=*/false);
	}
}

void UCataclysmMinionBodyComponent::BeginTheNextStrike(TWeakObjectPtr<const AActor> Target)
{
	const ACataclysmMinion* const Owner = Minion();
	const AActor* const Enemy = Target.Get();
	UAnimSequence* const Swing = Clip(Body->Clips.Strikes);
	if (bEnded || !Swing || !Enemy || UCataclysmSkillEffects::IsDead(Enemy) || UCataclysmSkillEffects::IsDead(Owner)
		|| UCataclysmSkillEffects::CannotAct(Owner)
		|| FVector::Dist2D(Enemy->GetActorLocation(), Owner->GetActorLocation()) - UCataclysmTargeting::BodyRadiusToward(Enemy, Owner->GetActorLocation())
			> Owner->AttackReachCm() + CataclysmMinionBodyComponentFile::ReachesForCm)
	{
		return;
	}
	float Rate = 1.0f;
	float Strike = 0.0f;
	HowItSwings(*Swing, Enemy, Rate, Strike);
	UCataclysmCreatureAnimInstance::StopJolt(Skeletal);
	if (UCataclysmCreatureAnimInstance::PlayOneShot(Skeletal, Swing, Rate) > 0.0f)
	{
		ClipStrikesAt = Now() + Strike / Rate;
	}
}

// ==========================================================================

ACataclysmMinion* UCataclysmMinionBodyComponent::Minion() const
{
	return Cast<ACataclysmMinion>(GetOwner());
}

FVector UCataclysmMinionBodyComponent::Foot() const
{
	const ACataclysmMinion* const Owner = Minion();
	return Owner ? Owner->GetActorLocation() - FVector(0.0f, 0.0f, Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())
				 : GivenFootAt;
}

double UCataclysmMinionBodyComponent::Now() const
{
	const UWorld* const World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

void UCataclysmMinionBodyComponent::ShowTheCone(bool bShown) const
{
	if (Cone)
	{
		Cone->SetVisibility(bShown);
	}
}
