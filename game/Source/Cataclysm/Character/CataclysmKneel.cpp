// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmKneel.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"

namespace CataclysmKneelFile
{
	/** A body that sags: how far it has got, from 0 to 1, and how it has been moved for that. */
	struct FSags
	{
		bool bDown = false;
		bool bStepping = false;
		float Share = 0.0f;
		float Stopped = 0.0f;
		double SteppedAt = 0.0;
		FTransform Moved;
	};
	TMap<TWeakObjectPtr<ACharacter>, FSags>& Sagging()
	{
		static TMap<TWeakObjectPtr<ACharacter>, FSags> Now;
		return Now;
	}

	/** Whom `NotBefore` keeps on its feet, and until when. */
	TMap<TWeakObjectPtr<ACharacter>, double>& GoesDownAt()
	{
		static TMap<TWeakObjectPtr<ACharacter>, double> Now;
		return Now;
	}

	/** Round its feet and forward, in the space the mesh hangs in. */
	FTransform SagOf(const ACharacter& Enemy, float Share)
	{
		const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(&Enemy);
		const FVector Feet(0.0, 0.0, -Enemy.GetSimpleCollisionHalfHeight() / FMath::Max(Enemy.GetActorScale3D().Z, 0.01));
		const FVector Down(0.0, 0.0, Creature && Creature->FloatsOrWearsARobe() ? -FCataclysmKneel::SinksCm * Share : 0.0);
		return FTransform(-Feet) * FTransform(FRotator(-FCataclysmKneel::LeansDegrees * Share, 0.0f, 0.0f)) * FTransform(Feet + Down);
	}

	void StepSag(ACharacter& Enemy)
	{
		FSags* const Its = Sagging().Find(&Enemy);
		UWorld* const World = Enemy.GetWorld();
		USkeletalMeshComponent* const Mesh = Enemy.GetMesh();
		if (!Its || !World || !Mesh)
		{
			Sagging().Remove(&Enemy);
			return;
		}
		Its->bStepping = false;
		const float Passed = static_cast<float>(World->GetTimeSeconds() - Its->SteppedAt);
		Its->SteppedAt = World->GetTimeSeconds();
		Its->Share = FMath::Clamp(Its->Share + (Its->bDown ? Passed / FCataclysmKneel::SagsSeconds : -Passed / FCataclysmKneel::UpSeconds), 0.0f, 1.0f);
		Its->Stopped = FMath::Clamp(Its->Stopped + (Its->bDown ? 1.0f : -1.0f) * Passed / FCataclysmKneel::StopsSeconds, 0.0f, 1.0f);
		// ONE THAT DIES falls in its own time at once, and one that already lies as a heap of loose bones is not moved any more.
		if (UCataclysmSkillEffects::IsDead(&Enemy))
		{
			Its->Stopped = 0.0f;
		}
		Mesh->GlobalAnimRateScale = 1.0f - Its->Stopped;
		if (!Mesh->IsSimulatingPhysics())
		{
			// WHAT WAS MOVED BEFORE IS TAKEN BACK FIRST, so that a body somebody else has moved meanwhile keeps that.
			const FTransform Sag = SagOf(Enemy, FMath::InterpEaseOut(0.0f, 1.0f, Its->Share, 2.0f));
			const FTransform Before = Its->Moved;
			Its->Moved = Sag;
			// ONE THAT SLIDES leans round its feet where it is seen, and those stand off by so much.
			const FTransform Slid = FCataclysmBodySlide::TransformNow(&Enemy);
			Mesh->SetRelativeTransform(Mesh->GetRelativeTransform() * Slid.Inverse() * Before.Inverse() * Sag * Slid);
		}
		if (!Its->bDown && Its->Share <= 0.0f && Its->Stopped <= 0.0f)
		{
			Sagging().Remove(&Enemy);
			return;
		}
		if (!Its->bDown || Its->Share < 1.0f || Its->Stopped < 1.0f)
		{
			Its->bStepping = true;
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(&Enemy, [&Enemy]() { StepSag(Enemy); }));
		}
	}

	void Sag(ACharacter& Enemy, bool bDown)
	{
		for (auto It = Sagging().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		FSags* Its = Sagging().Find(&Enemy);
		if (!Its && !bDown)
		{
			return;
		}
		if (!Its)
		{
			Its = &Sagging().Add(&Enemy);
		}
		Its->bDown = bDown;
		if (!Its->bStepping)
		{
			Its->SteppedAt = Enemy.GetWorld()->GetTimeSeconds();
			StepSag(Enemy);
		}
	}
}

TArray<FString> FCataclysmKneel::PathsFor(const FString& BodyName)
{
	const FString Name = TEXT("Kneel_") + BodyName;
	return {FString::Printf(TEXT("/Game/EnemyMovementsFromPacks/%s.%s"), *Name, *Name),
			FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Skills/%s.%s"), *Name, *Name)};
}

UAnimSequence* FCataclysmKneel::ClipFor(const USkeletalMesh* Body)
{
	if (!Body)
	{
		return nullptr;
	}
	// A BODY WITHOUT A CLIP IS LOOKED FOR ONCE, and a clip that is in memory is found without a look at the disk.
	static TSet<FName> WithoutOne;
	if (WithoutOne.Contains(Body->GetFName()))
	{
		return nullptr;
	}
	for (const FString& Path : PathsFor(Body->GetName()))
	{
		if (UAnimSequence* Known = FindObject<UAnimSequence>(nullptr, *Path))
		{
			return Known;
		}
		if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)))
		{
			if (UAnimSequence* Loaded = LoadObject<UAnimSequence>(nullptr, *Path))
			{
				return Loaded;
			}
		}
	}
	WithoutOne.Add(Body->GetFName());
	return nullptr;
}

bool FCataclysmKneel::Kneels(const ACharacter* Enemy)
{
	return Enemy && UCataclysmSkillEffects::IsStunned(Enemy) && !UCataclysmSkillEffects::IsKnockedDown(Enemy)
		&& !UCataclysmSkillEffects::IsDead(Enemy);
}

bool FCataclysmKneel::HoldsItsPace(ACharacter* Enemy)
{
	return CataclysmKneelFile::Sagging().Contains(Enemy);
}

FTransform FCataclysmKneel::SagNow(const ACharacter* Enemy)
{
	const CataclysmKneelFile::FSags* const Its =
		CataclysmKneelFile::Sagging().IsEmpty() ? nullptr : CataclysmKneelFile::Sagging().Find(const_cast<ACharacter*>(Enemy));
	return Its ? Its->Moved : FTransform::Identity;
}

void FCataclysmKneel::Watch(ACharacter* Enemy)
{
	UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Enemy);
	if (!AbilitySystem)
	{
		return;
	}
	for (const FGameplayTag& Tag : {UCataclysmSkillEffects::StunnedTag(), UCataclysmSkillEffects::KnockedDownTag()})
	{
		if (Tag.IsValid())
		{
			FOnGameplayEffectTagCountChanged& Changed = AbilitySystem->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved);
			Changed.RemoveAll(Enemy);
			Changed.AddWeakLambda(Enemy, [Enemy](const FGameplayTag, int32) { Refresh(Enemy); });
		}
	}
	// ITS CLIP COMES WITH IT and not at the first blow that stuns. A moment later, when the creature has put its body on.
	if (UWorld* const World = Enemy->GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Enemy, [Enemy]()
		{
			const USkeletalMesh* const Body = Enemy->GetMesh() ? Enemy->GetMesh()->GetSkeletalMeshAsset() : nullptr;
			static TSet<FName> Asked;
			if (!Body || Asked.Contains(Body->GetFName()))
			{
				return;
			}
			Asked.Add(Body->GetFName());
			TArray<FString> Here = PathsFor(Body->GetName());
			Here.RemoveAll([](const FString& Path) { return !FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)); });
			if (!Here.IsEmpty())
			{
				FCataclysmReadyAssets::LoadAhead(Here, /*bWait=*/false);
			}
		}));
	}
}

void FCataclysmKneel::NotBefore(ACharacter* Enemy, float Seconds)
{
	UWorld* const World = Enemy ? Enemy->GetWorld() : nullptr;
	if (!World || Seconds <= 0.0f)
	{
		return;
	}
	auto& All = CataclysmKneelFile::GoesDownAt();
	for (auto It = All.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	const double Then = World->GetTimeSeconds() + Seconds;
	double& Its = All.FindOrAdd(Enemy);
	Its = FMath::Max(Its, Then);
	FTimerHandle Goes;
	World->GetTimerManager().SetTimer(Goes, FTimerDelegate::CreateWeakLambda(Enemy, [Enemy]()
	{
		// NOT WHILE A LATER ONE IS STILL TO COME, which asks again.
		const double* const Still = CataclysmKneelFile::GoesDownAt().Find(Enemy);
		if (Still && Enemy->GetWorld()->GetTimeSeconds() >= *Still - UE_KINDA_SMALL_NUMBER)
		{
			CataclysmKneelFile::GoesDownAt().Remove(Enemy);
			Refresh(Enemy);
		}
	}), Seconds, /*bLoop=*/false);
}

void FCataclysmKneel::Refresh(ACharacter* Enemy)
{
	USkeletalMeshComponent* Mesh = Enemy ? Enemy->GetMesh() : nullptr;
	if (!Mesh || !Mesh->GetSkeletalMeshAsset())
	{
		return;
	}
	const double* const Waits = CataclysmKneelFile::GoesDownAt().Find(Enemy);
	const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
	const bool bDown = Kneels(Enemy) && !(Creature && Creature->ShowsItsOwnStun())
		&& !(Waits && Enemy->GetWorld() && Enemy->GetWorld()->GetTimeSeconds() < *Waits);
	UAnimSequence* Clip = bDown ? ClipFor(Mesh->GetSkeletalMeshAsset()) : nullptr;
	CataclysmKneelFile::Sag(*Enemy, bDown && !Clip);

	if (UCataclysmCreatureAnimInstance::On(Mesh))
	{
		if (Clip)
		{
			UCataclysmCreatureAnimInstance::HoldOver(Mesh, Clip, DownSeconds);
		}
		else
		{
			UCataclysmCreatureAnimInstance::LetGo(Mesh, UpSeconds);
		}
		return;
	}

	// A BODY WITH AN ANIMATION GRAPH OF ITS OWN, the Brute's and the player's: in the graph's slot. Nothing else is played there while it is stunned, because a
	// stunned enemy neither strikes nor flinches (`FCataclysmFlinchFacts::bCannotAct`).
	UAnimInstance* Graph = Mesh->GetAnimInstance();
	if (!Graph || Mesh->GetAnimationMode() != EAnimationMode::AnimationBlueprint)
	{
		return;
	}
	const FName Slot = UCataclysmCreatureAnimInstance::SlotName;
	if (Clip)
	{
		constexpr int32 LongerThanAnyStun = 1000;
		Graph->PlaySlotAnimationAsDynamicMontage(Clip, Slot, DownSeconds, UpSeconds, /*InPlayRate=*/1.0f, LongerThanAnyStun);
	}
	else if (UAnimMontage* Playing = Graph->GetCurrentActiveMontage())
	{
		// ONLY THE KNEE IS STOPPED, never what else the slot plays.
		const TArray<FSlotAnimationTrack>& Tracks = Playing->SlotAnimTracks;
		const UAnimSequenceBase* Plays = !Tracks.IsEmpty() && !Tracks[0].AnimTrack.AnimSegments.IsEmpty()
			? Tracks[0].AnimTrack.AnimSegments[0].GetAnimReference().Get() : nullptr;
		if (Plays && PathsFor(Mesh->GetSkeletalMeshAsset()->GetName()).Contains(Plays->GetPathName()))
		{
			Graph->Montage_Stop(UpSeconds, Playing);
		}
	}
}
