// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

/**
 * WHOSE BODY THE SIEGE COMMANDER GETS, `-CataclysmLooksOf=Armours`: the War Gunner and the Shieldbearer in every armour their art packs bring, with the player
 * beside them, once from the game's own camera and three times as near as it goes. The project owner chooses from it (2026-12-23). Needs both packs in this tree
 * with the files of their armours, which the packaged game does not use.
 */
namespace CataclysmArmourShots
{
	using namespace CataclysmModelLookShots;

	struct FArmour
	{
		/** One word, because the tool reads it from the log. */
		const TCHAR* Name;
		UClass* (*Class)();
		const TCHAR* Body;
		const TCHAR* Idle;
		/** Where it stands, as `EnemiesAt` counts. */
		double UpCm;
		double RightCm;
	};

	const TCHAR* const GunnerIdle = TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Animations/Idle.Idle");
	const TCHAR* const ShieldIdle = TEXT("/Game/ParagonTerra/Characters/Heroes/Terra/Animations/Idle.Idle");
	constexpr double GunnersUpCm = 220.0;
	constexpr double ShieldsUpCm = -80.0;

	const FArmour Armours[] = {
		{TEXT("Gunner_as_packed"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Meshes/Murdock.Murdock"), GunnerIdle, GunnersUpCm, -402.0},
		{TEXT("Gunner_Executioner"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/A_Executioner/Mesh/Murdock_Executioner.Murdock_Executioner"), GunnerIdle, GunnersUpCm, -287.0},
		{TEXT("Gunner_Magma"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/CS_Magma/Mesh/Murdock_Magma.Murdock_Magma"), GunnerIdle, GunnersUpCm, -172.0},
		{TEXT("Gunner_MatteBlack_as_in_the_game"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/CS_MatteBlack/Mesh/Murdock_SF.Murdock_SF"), GunnerIdle, GunnersUpCm, -57.0},
		{TEXT("Gunner_Corrupt"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier2/Corrupt/Meshes/Murdock_Corrupt.Murdock_Corrupt"), GunnerIdle, GunnersUpCm, 57.0},
		{TEXT("Gunner_Merc"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier2/Merc/Meshes/Murdock_Merc.Murdock_Merc"), GunnerIdle, GunnersUpCm, 172.0},
		{TEXT("Gunner_Shogun"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier_1_5/Shogun/Meshes/Murdock_Shogun_GDC.Murdock_Shogun_GDC"), GunnerIdle, GunnersUpCm, 287.0},
		{TEXT("Gunner_Wasteland"), &ACataclysmGunnerCharacter::StaticClass,
		 TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier_1_5/Wasteland/Mesh/Murdock_Wasteland_GDC.Murdock_Wasteland_GDC"), GunnerIdle, GunnersUpCm,
		 402.0},
		{TEXT("Shieldbearer_as_in_the_game"), &ACataclysmShieldbearerCharacter::StaticClass,
		 TEXT("/Game/ParagonTerra/Characters/Heroes/Terra/Meshes/Terra.Terra"), ShieldIdle, ShieldsUpCm, -340.0},
		{TEXT("Shieldbearer_GryphonKnight"), &ACataclysmShieldbearerCharacter::StaticClass,
		 TEXT("/Game/ParagonTerra/Characters/Heroes/Terra/Skins/GryphonKnight/Meshes/Terra_GryphonKnight.Terra_GryphonKnight"), ShieldIdle, ShieldsUpCm, -170.0},
		{TEXT("Shieldbearer_MountainForge"), &ACataclysmShieldbearerCharacter::StaticClass,
		 TEXT("/Game/ParagonTerra/Characters/Heroes/Terra/Skins/MountainForge/Meshes/Terra_MountainForge.Terra_MountainForge"), ShieldIdle, ShieldsUpCm, 170.0},
	};
	constexpr int32 First = 4;
	constexpr float FarCm = 800.0f;
	/** As near as the player's own camera goes. */
	constexpr float NearCm = 500.0f;
	/** THEY FACE THE CAMERA, which looks from below in the picture. */
	const FRotator TowardTheCamera(0.0, 180.0, 0.0);

	/** The player goes there and the camera with it. */
	void LookFrom(FStage& Stage, const FVector2D& At, float CameraCm)
	{
		ACataclysmPlayerCharacter& Player = *Stage.Player;
		Player.TeleportTo(Stage.Spot(At, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), TowardTheCamera, /*bIsATest=*/false, /*bNoCheck=*/true);
		Player.AddCameraZoom((Player.GetTargetCameraDistance() - CameraCm) / 100.0f);
	}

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
		for (const FArmour& Each : Armours)
		{
			UClass* const Class = Each.Class();
			const float HalfHeight = Class->GetDefaultObject<ACataclysmEnemyCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			ACataclysmEnemyCharacter* const One = Stage.World->SpawnActor<ACataclysmEnemyCharacter>(
				Class, Stage.Spot(FVector2D(Each.UpCm, Each.RightCm), HalfHeight), TowardTheCamera, Parameters);
			USkeletalMesh* const Body = LoadObject<USkeletalMesh>(nullptr, Each.Body);
			UAnimSequence* const Idle = LoadObject<UAnimSequence>(nullptr, Each.Idle);
			if (One && Body)
			{
				One->DetachFromControllerPendingDestroy();
				One->GetCharacterMovement()->bRunPhysicsWithNoController = true;
				One->SetHealth(100000000.0f);
				One->GetMesh()->SetSkeletalMesh(Body);
			}
			// THE NEW BODY HAS FORGOTTEN THE CLIP THE OLD ONE STOOD IN, so it is given it again.
			if (!One || !Body || !Idle || !UCataclysmCreatureAnimInstance::HoldOver(One->GetMesh(), Idle, 0.1f))
			{
				UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: %s does not stand there; the files of its armour have to be copied into this tree"), Each.Name);
			}
			Stage.Staged.Add(One);
		}
	}

	void SayWhereTheyAre(FStage& Stage, const TCHAR* View, double FromRightCm, double ToRightCm, double UpCm)
	{
		for (const FArmour& Each : Armours)
		{
			if (Each.UpCm == UpCm && Each.RightCm >= FromRightCm && Each.RightCm <= ToRightCm)
			{
				const FVector2D At(Each.UpCm, Each.RightCm);
				Stage.SayWhere(*FString::Printf(TEXT("%s_%s"), View, Each.Name), Stage.Spot(At - FVector2D(0.0, 50.0)), Stage.Spot(At + FVector2D(0.0, 50.0), 200.0f));
			}
		}
	}

	void AllOfThem(FStage& Stage)
	{
		StandThem(Stage);
		// NO WARNING ON THE FLOOR: its red would colour what is to be judged.
		for (TActorIterator<ACataclysmTelegraphMarker> Warning(Stage.World.Get()); Warning; ++Warning)
		{
			Warning->SetActorHiddenInGame(true);
		}
		LookFrom(Stage, FVector2D(0.0, 0.0), FarCm);
	}

	void GunnersLeft(FStage& Stage)
	{
		LookFrom(Stage, FVector2D(90.0, -230.0), NearCm);
	}

	void GunnersRight(FStage& Stage)
	{
		LookFrom(Stage, FVector2D(90.0, 230.0), NearCm);
	}

	void Shieldbearers(FStage& Stage)
	{
		LookFrom(Stage, FVector2D(-210.0, -85.0), NearCm);
	}

	// WHERE THEY ARE IN A PICTURE IS SAID LATER THAN THE CAMERA IS SENT, because it takes a moment to get there.
	void SayAll(FStage& Stage)
	{
		SayWhereTheyAre(Stage, TEXT("far"), -1000.0, 1000.0, GunnersUpCm);
		SayWhereTheyAre(Stage, TEXT("far"), -1000.0, 1000.0, ShieldsUpCm);
	}

	void SayLeft(FStage& Stage)
	{
		SayWhereTheyAre(Stage, TEXT("near"), -1000.0, 0.0, GunnersUpCm);
	}

	void SayRight(FStage& Stage)
	{
		SayWhereTheyAre(Stage, TEXT("near"), 0.0, 1000.0, GunnersUpCm);
	}

	void SayShields(FStage& Stage)
	{
		SayWhereTheyAre(Stage, TEXT("near"), -1000.0, 1000.0, ShieldsUpCm);
	}

	TArray<FString> Files()
	{
		TArray<FString> All = {GunnerIdle, ShieldIdle};
		for (const FArmour& Each : Armours)
		{
			All.Add(Each.Body);
		}
		return All;
	}

	/** It has no cost of its own to measure: bodies that the game draws anyway. */
	void Nothing(FStage&)
	{
	}

	const FMoment Moments[] = {{0.1f, &AllOfThem}, {2.4f, &SayAll},	 {2.6f, &GunnersLeft},	 {4.4f, &SayLeft},
							   {4.6f, &GunnersRight}, {6.4f, &SayRight}, {6.6f, &Shieldbearers}, {8.4f, &SayShields}};

	const FAdds All(FList{TEXT("Armours"), &Files, Moments, 9.0f, &Nothing, TEXT("nothing more")});
}

#endif // !UE_BUILD_SHIPPING
