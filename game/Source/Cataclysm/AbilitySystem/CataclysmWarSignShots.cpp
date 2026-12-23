// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "Cataclysm.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

/** What the picture run shows of War: its signs, on the enemies and on the player. EACH IS ON A PALE IMP AND ON A DARK
 * SOLDIER BESIDE IT, because what is white is lost on the first and what is brown on the second (the coordinating session, 2026-12-23). */
namespace CataclysmWarSignShots
{
	using namespace CataclysmModelLookShots;

	/** One sign on one body, struck from where the player stands. Answers the first of its looks. */
	ACataclysmModelLook* Put(FStage& Stage, AActor* On, ECataclysmWarSign Sign, int32 Steps, float Seconds)
	{
		if (!On)
		{
			return nullptr;
		}
		FCataclysmWarSignAsk Ask;
		Ask.Sign = Sign;
		Ask.Steps = Steps;
		Ask.Seconds = Seconds;
		Ask.From = Stage.Player->GetActorLocation();
		const TArray<ACataclysmModelLook*> Shown = FCataclysmWarSigns::Show(*Stage.Player, *On, Ask);
		return Shown.IsEmpty() ? nullptr : Shown[0];
	}

	/** The three enemies and the follower stand there already; each soldier comes after them, further from the middle than its Imp. */
	constexpr int32 FirstSoldier = 4;
	constexpr double SoldierFurtherCm = 130.0;

	FVector2D SoldierAt(int32 Which)
	{
		return EnemiesAt[Which] + FVector2D(0.0, EnemiesAt[Which].Y < 0.0 ? -SoldierFurtherCm : SoldierFurtherCm);
	}

	/** Once for the whole run. */
	void StandTheSoldiers(FStage& Stage)
	{
		if (Stage.Staged.Num() > FirstSoldier)
		{
			return;
		}
		// WITHOUT A FOLLOWER its place is kept, so that the soldiers' numbers hold.
		Stage.Staged.SetNum(FirstSoldier);
		const float HalfHeight = GetDefault<ACataclysmLegionaryCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 Which = 0; Which < UE_ARRAY_COUNT(EnemiesAt); ++Which)
		{
			ACataclysmEnemyCharacter* Soldier = Stage.World->SpawnActor<ACataclysmLegionaryCharacter>(
				ACataclysmLegionaryCharacter::StaticClass(), Stage.Spot(SoldierAt(Which), HalfHeight), (-FVector(SoldierAt(Which), 0.0)).Rotation(), Parameters);
			if (Soldier)
			{
				Soldier->DetachFromControllerPendingDestroy();
				Soldier->GetCharacterMovement()->bRunPhysicsWithNoController = true;
				Soldier->SetHealth(100000000.0f);
			}
			if (!Soldier || !Soldier->GetMesh()->GetSkeletalMeshAsset())
			{
				UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: a soldier of War has no body here; its pack has to be copied into this tree"));
			}
			Stage.Staged.Add(Soldier);
		}
	}

	void OnEnemy(FStage& Stage, int32 Which, ECataclysmWarSign Sign, int32 Steps, float Seconds)
	{
		for (const int32 One : {Which, FirstSoldier + Which})
		{
			Stage.Expect(Put(Stage, Stage.Staged[One].Get(), Sign, Steps, Seconds), TEXT("War's signs"));
		}
	}

	/** Where on the picture a sign on one of the three enemies is: at the legs, or above them. */
	void SayWhere(const TCHAR* Name, const FStage& Stage, int32 Which, bool bLegs)
	{
		Stage.SayWhere(Name, Stage.Spot(EnemiesAt[Which] - FVector2D(0.0, 45.0), bLegs ? 0.0f : 60.0f),
					   Stage.Spot(EnemiesAt[Which] + FVector2D(0.0, 45.0), bLegs ? 80.0f : 150.0f));
	}

	void First(FStage& Stage)
	{
		StandTheSoldiers(Stage);
		OnEnemy(Stage, 0, ECataclysmWarSign::Plates, 8, 2.8f);
		SayWhere(TEXT("plates"), Stage, 0, false);
		OnEnemy(Stage, 1, ECataclysmWarSign::Earth, 1, 2.8f);
		SayWhere(TEXT("clay_ankles"), Stage, 1, true);
		OnEnemy(Stage, 2, ECataclysmWarSign::Bolt, 1, 2.8f);
		SayWhere(TEXT("bolt"), Stage, 2, true);
	}

	void Second(FStage& Stage)
	{
		OnEnemy(Stage, 0, ECataclysmWarSign::LeatherEnds, 1, 2.6f);
		SayWhere(TEXT("leather"), Stage, 0, false);
		OnEnemy(Stage, 1, ECataclysmWarSign::Earth, 3, 2.6f);
		SayWhere(TEXT("clay_hips"), Stage, 1, true);
		OnEnemy(Stage, 2, ECataclysmWarSign::Stake, 1, 2.6f);
		SayWhere(TEXT("stake"), Stage, 2, true);
		Stage.Expect(Put(Stage, Stage.Player.Get(), ECataclysmWarSign::BannerCloth, 1, 5.2f), TEXT("War's cloth"));
		Stage.SayWhere(TEXT("cloth"), Stage.Spot(FVector2D(0.0, -60.0), 20.0f), Stage.Spot(FVector2D(0.0, 60.0), 140.0f));
	}

	void Third(FStage& Stage)
	{
		// PAIRS THAT SKILLS LAY TOGETHER must still be told apart: a spike in clay, a cut between plates.
		OnEnemy(Stage, 0, ECataclysmWarSign::OpenCut, 3, 2.4f);
		SayWhere(TEXT("cut"), Stage, 0, false);
		OnEnemy(Stage, 1, ECataclysmWarSign::Earth, 2, 2.4f);
		SayWhere(TEXT("clay_knees"), Stage, 1, true);
		OnEnemy(Stage, 1, ECataclysmWarSign::Spike, 1, 2.4f);
		SayWhere(TEXT("spike"), Stage, 1, true);
		OnEnemy(Stage, 2, ECataclysmWarSign::OpenCut, 1, 2.4f);
		SayWhere(TEXT("cut_small"), Stage, 2, false);
		OnEnemy(Stage, 2, ECataclysmWarSign::Plates, 3, 2.4f);
		SayWhere(TEXT("plates_three"), Stage, 2, false);
	}

	/** Those that are no models: the stripe of chalk, and the knee of whoever is stunned. */
	void Fourth(FStage& Stage)
	{
		for (const int32 One : {0, FirstSoldier})
		{
			const AActor* On = Stage.Staged[One].Get();
			if (!On || !FCataclysmWarPaint::Stripe(*On, 2.4f))
			{
				UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: the stripe of chalk could not be put on; has its material been made?"));
			}
		}
		SayWhere(TEXT("stripe"), Stage, 0, false);
		for (const int32 One : {1, FirstSoldier + 1})
		{
			if (AActor* On = Stage.Staged[One].Get())
			{
				// IT DOES NOT TAKE where one was stunned seconds ago, which the next floor's scene is late enough for.
				if (!UCataclysmSkillEffects::ApplyStun(Stage.Player.Get(), On, 2.4f, 1.0f, /*bStunIsDesigned=*/true))
				{
					UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: %s could not be stunned"), *On->GetName());
				}
			}
		}
		SayWhere(TEXT("knee"), Stage, 1, false);
	}

	/** As much as twelve enemies wear at worst, four times over on each of the three that stand here. */
	void Costliest(FStage& Stage)
	{
		for (int32 Index = 0; Index < 12; ++Index)
		{
			AActor* On = Stage.Staged[Index % 3].Get();
			Stage.Expect(Put(Stage, On, ECataclysmWarSign::Earth, 3, 3.0f), TEXT("War's signs"));
			Stage.Expect(Put(Stage, On, ECataclysmWarSign::Plates, 8, 3.0f), TEXT("War's signs"));
			Stage.Expect(Put(Stage, On, ECataclysmWarSign::LeatherEnds, 1, 3.0f), TEXT("War's signs"));
		}
	}

	/** Four looks on one enemy, the most that one sign is. */
	ACataclysmModelLook* ClayToTheHips(FStage& Stage, AActor& Body)
	{
		return Put(Stage, &Body, ECataclysmWarSign::Earth, 3, 0.9f);
	}

	TArray<FString> Files()
	{
		TArray<ECataclysmWarSign> All;
		for (int32 Index = 0; Index < static_cast<int32>(ECataclysmWarSign::Count); ++Index)
		{
			All.Add(static_cast<ECataclysmWarSign>(Index));
		}
		TArray<FString> Its = FCataclysmWarSigns::FilesOf(All);
		Its.Add(FCataclysmWarPaint::StripeFile());
		return Its;
	}

	const FMoment Moments[] = {{0.2f, &First}, {3.2f, &Second}, {6.0f, &Third}, {8.8f, &Fourth}};

	const FAdds Wars(FList{TEXT("War"), &Files, Moments, 12.0f, &Costliest, TEXT("clay to the hips, eight plates and leather, twelve times"), &ClayToTheHips,
						   TEXT("clay to the hips, four looks")});
}

#endif // !UE_BUILD_SHIPPING
