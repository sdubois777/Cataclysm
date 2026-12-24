// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmKneel.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

/**
 * TWO WAYS TO KNEEL, SIDE BY SIDE, `-CataclysmLooksOf=Knee`: the four soldiers of War whose art pack has a kneeling loop of its own play that one on the left
 * and ours on the right, so that one of the two can be chosen for all four (the coordinating session, 2026-12-23). Needs their packs in this tree.
 */
namespace CataclysmKneelShots
{
	using namespace CataclysmModelLookShots;

	struct FSoldier
	{
		UClass* (*Class)();
		/** The middle between its two, as `EnemiesAt` counts. */
		double UpCm;
		double RightCm;
		const TCHAR* PacksLoop;
	};

	const FSoldier Soldiers[] = {
		{&ACataclysmArcherCharacter::StaticClass, 190.0, -290.0, TEXT("/Game/ParagonSparrow/Characters/Heroes/Sparrow/Animations/Stunned_Loop.Stunned_Loop")},
		{&ACataclysmGunnerCharacter::StaticClass, 190.0, 0.0, TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Animations/Stunned_Loop.Stunned_Loop")},
		{&ACataclysmLegionaryCharacter::StaticClass, 190.0, 290.0, TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Animations/Stunned_Loop.Stunned_Loop")},
		{&ACataclysmShieldbearerCharacter::StaticClass, -150.0, 0.0, TEXT("/Game/ParagonTerra/Characters/Heroes/Terra/Animations/Stun_Idle.Stun_Idle")},
	};
	constexpr double HalfApartCm = 75.0;
	constexpr int32 First = 4;

	/** Once for the whole run. The three enemies and the follower that stand there already are hidden: their places are needed. */
	void StandThem(FStage& Stage)
	{
		if (Stage.Staged.Num() > First)
		{
			return;
		}
		for (const TWeakObjectPtr<AActor>& Other : Stage.Staged)
		{
			if (Other.IsValid())
			{
				Other->SetActorHiddenInGame(true);
			}
		}
		Stage.Staged.SetNum(First);
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (const FSoldier& Each : Soldiers)
		{
			for (const double Side : {-HalfApartCm, HalfApartCm})
			{
				UClass* const Class = Each.Class();
				const float HalfHeight = Class->GetDefaultObject<ACataclysmEnemyCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				// THEY FACE THE CAMERA, which looks from below in the picture.
				ACataclysmEnemyCharacter* const One = Stage.World->SpawnActor<ACataclysmEnemyCharacter>(
					Class, Stage.Spot(FVector2D(Each.UpCm, Each.RightCm + Side), HalfHeight), FRotator(0.0, 180.0, 0.0), Parameters);
				if (One)
				{
					One->DetachFromControllerPendingDestroy();
					One->GetCharacterMovement()->bRunPhysicsWithNoController = true;
					One->SetHealth(100000000.0f);
				}
				if (!One || !One->GetMesh()->GetSkeletalMeshAsset())
				{
					UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: %s has no body here; its pack has to be copied into this tree"), *Class->GetName());
				}
				Stage.Staged.Add(One);
			}
		}
	}

	void Kneel(FStage& Stage)
	{
		StandThem(Stage);
		for (int32 Which = 0; Which < UE_ARRAY_COUNT(Soldiers); ++Which)
		{
			const ACharacter* const Packs = Cast<ACharacter>(Stage.Staged[First + 2 * Which].Get());
			ACharacter* const Ours = Cast<ACharacter>(Stage.Staged[First + 2 * Which + 1].Get());
			UAnimSequence* const Loop = LoadObject<UAnimSequence>(nullptr, Soldiers[Which].PacksLoop);
			if (!Packs || !Loop || !UCataclysmCreatureAnimInstance::HoldOver(Packs->GetMesh(), Loop, FCataclysmKneel::DownSeconds))
			{
				UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: the pack's loop could not be played: %s"), Soldiers[Which].PacksLoop);
			}
			if (!Ours || !FCataclysmKneel::ClipFor(Ours->GetMesh()->GetSkeletalMeshAsset())
				|| !UCataclysmSkillEffects::ApplyStun(Stage.Player.Get(), Ours, 4.0f, 1.0f, /*bStunIsDesigned=*/true))
			{
				UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: our knee is not shown on number %d; has tools/generate_kneeling.py run?"), Which);
			}
		}
	}

	void RiseAgain(FStage& Stage)
	{
		for (int32 Which = 0; Which < UE_ARRAY_COUNT(Soldiers); ++Which)
		{
			if (const ACharacter* const Packs = Cast<ACharacter>(Stage.Staged[First + 2 * Which].Get()))
			{
				UCataclysmCreatureAnimInstance::LetGo(Packs->GetMesh(), FCataclysmKneel::UpSeconds);
			}
		}
	}

	TArray<FString> Files()
	{
		TArray<FString> All;
		for (const FSoldier& Each : Soldiers)
		{
			All.Add(Each.PacksLoop);
		}
		return All;
	}

	/** It has no cost of its own to measure: a clip in place of another. */
	void Nothing(FStage&)
	{
	}

	const FMoment Moments[] = {{0.2f, &Kneel}, {4.2f, &RiseAgain}};

	const FAdds Knees(FList{TEXT("Knee"), &Files, Moments, 10.0f, &Nothing, TEXT("nothing more")});
}

#endif // !UE_BUILD_SHIPPING
