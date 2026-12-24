// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorObject.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "EngineUtils.h"
#include "Items/CataclysmDroppedItem.h"

ACataclysmFloorObject::ACataclysmFloorObject()
{
	// NOTHING TICKS. The HUD asks for it each frame and the game mode answers a choice; it does nothing on its own.
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ACataclysmFloorObject::PutOnItsLook()
{
	using FRoom = FCataclysmPlacedThingRoom;

	if (Look)
	{
		return;
	}
	Look = UCataclysmPlacedThingLook::PutOn(*this, FCataclysmPlacedThings::OfRule(RuleKey, Kind), /*FloorBelowCm=*/0.0f);
	if (!Look || !FRoom::TakeRoom(*this, *Look))
	{
		return;
	}
	// IT STOPS BODIES AND NOTHING ELSE: a shot, a line of sight and the cursor pass it, as they passed the thing without one.
	Body = NewObject<UCapsuleComponent>(this);
	Body->InitCapsuleSize(FRoom::RadiusOf(*Look->Row()), FRoom::HalfHeightOf(*Look->Row()));
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, FRoom::HalfHeightOf(*Look->Row())));
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Body->SetGenerateOverlapEvents(false);
	Body->CanCharacterStepUpOn = ECB_No;
	Body->SetCanEverAffectNavigation(false);
	Body->SetupAttachment(RootComponent);
	Body->RegisterComponent();
}

bool ACataclysmFloorObject::IsWithinReachOf(const FVector& Standing) const
{
	return FVector::Dist2D(Standing, GetActorLocation()) - FCataclysmPlacedThingRoom::SolidRadiusOf(this)
		<= UCataclysmDropPickup::PickupRangeCm;
}

float ACataclysmFloorObject::NameHeight() const
{
	return Look && Look->IsShown() ? Look->Row()->HeightCm + NameAboveTheModelCm : NameHeightCm;
}

const FCataclysmFloorObjectChoice* ACataclysmFloorObject::ChoiceOf(FName ChoiceKey) const
{
	return Choices.FindByPredicate(
		[ChoiceKey](const FCataclysmFloorObjectChoice& Choice) { return Choice.Key == ChoiceKey; });
}

void ACataclysmFloorObject::ObjectsToName(const UWorld* World, const FVector& Standing, float Range,
										  TArray<ACataclysmFloorObject*>& Out)
{
	Out.Reset();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACataclysmFloorObject> It(World); It; ++It)
	{
		ACataclysmFloorObject* Object = *It;
		if (IsValid(Object) && FVector::Dist2D(Object->GetActorLocation(), Standing) <= Range)
		{
			Out.Add(Object);
		}
	}
	Out.Sort([&Standing](const ACataclysmFloorObject& A, const ACataclysmFloorObject& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Standing)
			< FVector::DistSquared2D(B.GetActorLocation(), Standing);
	});
}
