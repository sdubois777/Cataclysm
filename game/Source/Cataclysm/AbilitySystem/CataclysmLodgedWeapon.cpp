// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmLodgedWeapon.h"

#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

UCataclysmLodgedWeapon* UCataclysmLodgedWeapon::LodgeIn(AActor* Host, const FGameplayTagContainer& InSkillTags,
														 const FVector& CameFrom, float Seconds, FName Base, float Kept)
{
	UWorld* World = Host ? Host->GetWorld() : nullptr;
	if (!IsValid(Host) || !World || Seconds <= 0.0f)
	{
		return nullptr;
	}

	// ONE PER CREATURE: a second lodging moves the drawn weapon and restarts the clock.
	UCataclysmLodgedWeapon* Lodged = In(Host);
	if (!Lodged)
	{
		Lodged = NewObject<UCataclysmLodgedWeapon>(Host, NAME_None);
		if (!Lodged)
		{
			return nullptr;
		}
		Lodged->RegisterComponent();
	}
	Lodged->SkillTags = InSkillTags;

	// DRAWN WHEN THE MESH LOADS, as a buried axe is; see the class comment.
	UCataclysmBuriedWeapon::DrawWeaponIn(Host, Base, CameFrom, Lodged->DrawnWeapon, Kept);

	World->GetTimerManager().SetTimer(Lodged->GoesBack, Lodged, &UCataclysmLodgedWeapon::GoBack, Seconds,
									  /*bLoop=*/false);
	return Lodged;
}

UCataclysmLodgedWeapon* UCataclysmLodgedWeapon::In(const AActor* Host)
{
	return Host ? Host->FindComponentByClass<UCataclysmLodgedWeapon>() : nullptr;
}

void UCataclysmLodgedWeapon::GoBack()
{
	DestroyComponent();
}

void UCataclysmLodgedWeapon::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(GoesBack);
	}
	if (DrawnWeapon)
	{
		DrawnWeapon->DestroyComponent();
		DrawnWeapon = nullptr;
	}
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}
