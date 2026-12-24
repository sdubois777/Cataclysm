// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmSupplyWagonLook.h"

#include "Animation/AnimSequence.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The stand-in's size: a box as long and as wide as the wagon, and a flat one for the heap. */
	const FVector WagonBoxCm(350.0f, 180.0f, 160.0f);
	const FVector WagonFlatBoxCm(350.0f, 180.0f, 50.0f);

	constexpr uint8 WagonSeenIn(ECataclysmWagonCondition Condition)
	{
		return static_cast<uint8>(1u << static_cast<uint8>(Condition));
	}
	constexpr uint8 WagonWholeOnly = WagonSeenIn(ECataclysmWagonCondition::Whole);
	constexpr uint8 WagonDamagedOnly = WagonSeenIn(ECataclysmWagonCondition::Damaged);
	constexpr uint8 WagonBrokenOnly = WagonSeenIn(ECataclysmWagonCondition::Broken);
	constexpr uint8 WagonWhileItDrives = WagonWholeOnly | WagonDamagedOnly;

	/**
	 * HOW FAR THE DAMAGED WAGON LEANS, onto its broken wheel at the back on the right: its front up, its right side down.
	 *
	 * THESE AND EVERY PLACE BELOW ARE THE MODEL'S OWN (`tools/models/object_places.json`), where left is +Y. In the engine left
	 * is -Y, so each sideways place has the other sign here. `tools/tests/test_object_import.py` holds them against that file.
	 */
	const FRotator WagonLeans(4.4f, 0.2f, 4.6f);

	const FCataclysmWagonPart WagonParts[] = {
		{TEXT("body"), WagonWholeOnly, FVector::ZeroVector, FVector::ZeroVector, 0.0f},
		{TEXT("cloth"), WagonWholeOnly, FVector::ZeroVector, FVector::ZeroVector, 0.0f},
		{TEXT("body_damaged"), WagonDamagedOnly, FVector::ZeroVector, FVector::ZeroVector, 0.0f},
		{TEXT("cloth_damaged"), WagonDamagedOnly, FVector::ZeroVector, FVector::ZeroVector, 0.0f},
		{TEXT("ropes"), WagonWhileItDrives, FVector::ZeroVector, FVector(-5.2, 5.4, 14.5), 0.0f},
		{TEXT("wheel_back_left"), WagonWhileItDrives, FVector(-84.0, -78.0, 52.0), FVector(-88.0, -73.8, 51.7), 52.0f},
		{TEXT("wheel_back_right"), WagonWholeOnly, FVector(-84.0, 78.0, 52.0), FVector::ZeroVector, 52.0f},
		// IT HAS LOST A THIRD OF ITS RIM, so it is dragged and does not turn.
		{TEXT("wheel_back_right_broken"), WagonDamagedOnly, FVector::ZeroVector, FVector(-87.5, 81.7, 39.1), 0.0f},
		{TEXT("wheel_front_left"), WagonWhileItDrives, FVector(80.0, -78.0, 45.0), FVector(76.1, -73.9, 57.3), 45.0f},
		{TEXT("wheel_front_right"), WagonWhileItDrives, FVector(80.0, 78.0, 45.0), FVector(76.5, 81.6, 44.7), 45.0f},
		{TEXT("broken"), WagonBrokenOnly, FVector::ZeroVector, FVector::ZeroVector, 0.0f},
		{TEXT("cloth_broken"), WagonBrokenOnly, FVector::ZeroVector, FVector::ZeroVector, 0.0f},
	};

	/**
	 * THE BODY OF THE TWO WHO PULL: the Legionary's man in his winter skin and not in the golden armour the enemy wears, so
	 * that nobody takes them for enemies. A judgement, to be looked at. It is a mesh of the same skeleton
	 * (`game/docs/enemy-source-assets.md` names it as the Legionary's second choice), so the same clips play on it.
	 */
	const TCHAR* const WagonSoldierBody =
		TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Skins/Tier_1/Winter2016/Meshes/FengMaoWinter.FengMaoWinter");
	const TCHAR* const WagonSoldierWalks =
		TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Animations/Jog_Fwd.Jog_Fwd");
	const TCHAR* const WagonSoldierStands = TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Animations/Idle.Idle");
	const TCHAR* const WagonSoldierFalls =
		TEXT("/Game/ParagonFengMao/Characters/Heroes/FengMao/Animations/Death_Fwd.Death_Fwd");

	/** The jog slowed to a heavy walk at 2.5 m a second. A guess, to be looked at: the clip's own speed was not measured. */
	constexpr float WagonSoldierWalkRate = 0.6f;

	/** The second soldier's steps are this share of a clip behind the first's, so that the two do not move as one. */
	constexpr float WagonSoldierBehindShare = 0.4f;
}

UCataclysmSupplyWagonLook::UCataclysmSupplyWagonLook()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Movable);

	StandIn = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StandIn"));
	StandIn->SetupAttachment(this);
	StandIn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StandIn->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		StandIn->SetStaticMesh(Cube.Object);
	}
	StandIn->SetRelativeScale3D(WagonBoxCm / ACataclysmCharacterBase::BasicShapeSize);
	StandIn->SetRelativeLocation(FVector(0.0, 0.0, WagonBoxCm.Z * 0.5));
}

TConstArrayView<FCataclysmWagonPart> UCataclysmSupplyWagonLook::AllParts()
{
	return WagonParts;
}

FString UCataclysmSupplyWagonLook::PathOf(const FCataclysmWagonPart& Part)
{
	const FString Name = FString::Printf(TEXT("SM_War_SupplyWagon_%s"), Part.Name);
	return FString::Printf(TEXT("/Game/Models/WarThings/%s.%s"), *Name, *Name);
}

FTransform UCataclysmSupplyWagonLook::PlaceOf(const FCataclysmWagonPart& Part, ECataclysmWagonCondition Condition,
											  float RolledCm)
{
	const bool bDamaged = Condition == ECataclysmWagonCondition::Damaged;
	// A WHEEL'S TOP GOES FORWARD, which is its nose going down: a negative pitch.
	const FQuat Turned = Part.WheelRadiusCm > 0.0f
		? FQuat(FVector::YAxisVector, FMath::Fmod(static_cast<double>(RolledCm) / Part.WheelRadiusCm, UE_DOUBLE_TWO_PI))
		: FQuat::Identity;
	// BODY AND CANVAS WERE MADE LEANING. The ropes and the wheels were not, and the ropes come with a place alone.
	const bool bLeans = bDamaged && Part.Damaged != FVector::ZeroVector && Part.Whole != FVector::ZeroVector;
	const bool bBrokenWheel = bDamaged && Part.SeenIn == WagonDamagedOnly && Part.Damaged != FVector::ZeroVector;
	return FTransform((bLeans || bBrokenWheel ? WagonLeans.Quaternion() : FQuat::Identity) * Turned,
					  bDamaged ? Part.Damaged : Part.Whole);
}

FVector UCataclysmSupplyWagonLook::PlaceOfSoldier(int32 Which)
{
	// THE MIDDLE OF EACH ROPE'S LOOP, on the ground. The right one stands a little further back.
	return Which == 0 ? FVector(233.0, 45.0, 0.0) : FVector(244.0, -48.0, 0.0);
}

void UCataclysmSupplyWagonLook::Begin()
{
	TArray<UStaticMesh*> Meshes;
	for (const FCataclysmWagonPart& Part : AllParts())
	{
		UStaticMesh* Mesh = Cast<UStaticMesh>(CataclysmArtLookup::TryLoad(*PathOf(Part)));
		if (!Mesh)
		{
			// ALL OF IT OR THE BOX: a wagon without a wheel would look like a rule.
			Draw();
			return;
		}
		Meshes.Add(Mesh);
	}
	for (UStaticMesh* Mesh : Meshes)
	{
		UStaticMeshComponent* Drawn = NewObject<UStaticMeshComponent>(GetOwner());
		Drawn->SetupAttachment(this);
		Drawn->SetMobility(EComponentMobility::Movable);
		Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drawn->SetCanEverAffectNavigation(false);
		Drawn->SetStaticMesh(Mesh);
		Drawn->RegisterComponent();
		Parts.Add(Drawn);
	}

	USkeletalMesh* Man = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(WagonSoldierBody));
	WalkClip = Cast<UAnimSequence>(CataclysmArtLookup::TryLoad(WagonSoldierWalks));
	StandClip = Cast<UAnimSequence>(CataclysmArtLookup::TryLoad(WagonSoldierStands));
	FallClip = Cast<UAnimSequence>(CataclysmArtLookup::TryLoad(WagonSoldierFalls));
	for (int32 Which = 0; Man && WalkClip && StandClip && FallClip && Which < Soldiers; ++Which)
	{
		USkeletalMeshComponent* Drawn = NewObject<USkeletalMeshComponent>(GetOwner());
		Drawn->SetupAttachment(this);
		Drawn->SetMobility(EComponentMobility::Movable);
		Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drawn->SetCanEverAffectNavigation(false);
		Drawn->SetSkeletalMesh(Man);
		// The pack's front is +Y: the same -90 degrees every creature of it is turned by.
		Drawn->SetRelativeLocationAndRotation(PlaceOfSoldier(Which), FRotator(0.0f, -90.0f, 0.0f));
		Drawn->RegisterComponent();
		Pullers.Add(Drawn);
	}
	PlaySoldiersClip();
	Draw();
}

void UCataclysmSupplyWagonLook::SetCondition(ECataclysmWagonCondition Now)
{
	if (Condition == Now)
	{
		return;
	}
	Condition = Now;
	if (Now == ECataclysmWagonCondition::Broken)
	{
		PlaySoldiersClip();
	}
	Draw();
}

void UCataclysmSupplyWagonLook::SetRolled(float RolledCm)
{
	if (Rolled != RolledCm)
	{
		Rolled = RolledCm;
		Draw();
	}
}

void UCataclysmSupplyWagonLook::SetRolling(bool bNow)
{
	if (bRolling != bNow)
	{
		bRolling = bNow;
		PlaySoldiersClip();
	}
}

void UCataclysmSupplyWagonLook::PlaySoldiersClip()
{
	const bool bFall = Condition == ECataclysmWagonCondition::Broken;
	UAnimSequence* Clip = bFall ? FallClip : bRolling ? WalkClip : StandClip;
	for (int32 Which = 0; Which < Pullers.Num(); ++Which)
	{
		UCataclysmCreatureAnimInstance::PlayLoop(Pullers[Which], Clip, /*bLooping=*/!bFall,
												 !bFall && bRolling ? WagonSoldierWalkRate : 1.0f);
		if (!bFall && Which > 0)
		{
			Pullers[Which]->SetPosition(Clip->GetPlayLength() * WagonSoldierBehindShare, /*bFireNotifies=*/false);
		}
	}
}

void UCataclysmSupplyWagonLook::Draw()
{
	const bool bBroken = Condition == ECataclysmWagonCondition::Broken;
	StandIn->SetVisibility(!HasItsModel());
	const FVector Box = bBroken ? WagonFlatBoxCm : WagonBoxCm;
	StandIn->SetRelativeScale3D(Box / ACataclysmCharacterBase::BasicShapeSize);
	StandIn->SetRelativeLocation(FVector(0.0, 0.0, Box.Z * 0.5));
	for (int32 Which = 0; Which < Parts.Num(); ++Which)
	{
		const FCataclysmWagonPart& Part = AllParts()[Which];
		const bool bSeen = (Part.SeenIn & WagonSeenIn(Condition)) != 0;
		Parts[Which]->SetVisibility(bSeen);
		if (bSeen)
		{
			Parts[Which]->SetRelativeTransform(PlaceOf(Part, Condition, Rolled));
		}
	}
}
