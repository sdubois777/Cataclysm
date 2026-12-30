// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathWorn.h"

#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

namespace CataclysmDeathWornFile
{
	constexpr double Never = 1.0e9;
	/** The place of `Seconds` among the numbers a piece is told (`ACataclysmModelLook::NumbersEach`). */
	constexpr int32 HowLong = 1;
	/** What the ground's material calls hoarfrost, in `Bend`. */
	constexpr float Hoarfrost = 3.0f;
	constexpr float AskEverySeconds = 0.2f;

	ECataclysmDeathSign SignOf(bool bLinen)
	{
		return bLinen ? ECataclysmDeathSign::Linen : ECataclysmDeathSign::Earth;
	}
}

ACataclysmDeathWorn::ACataclysmDeathWorn()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	// AFTER THE BODIES HAVE MOVED, or a strip would hang where its arm was a frame ago.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetCanBeDamaged(false);
}

ACataclysmDeathWorn* ACataclysmDeathWorn::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ACataclysmDeathWorn> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				return *It;
			}
		}
	}
	return nullptr;
}

ACataclysmDeathWorn* ACataclysmDeathWorn::In(UWorld* World)
{
	if (!World || World->bIsTearingDown)
	{
		return nullptr;
	}
	if (ACataclysmDeathWorn* There = Find(World))
	{
		return There;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	return World->SpawnActor<ACataclysmDeathWorn>(StaticClass(), FTransform::Identity, Parameters);
}

bool ACataclysmDeathWorn::MakeSureItIsThere(EKind Kind)
{
	const int32 Which = static_cast<int32>(Kind);
	if (Drawn[Which])
	{
		return true;
	}
	const TArray<FString> Files = FCataclysmDeathSigns::FilesOf({CataclysmDeathWornFile::SignOf(Kind == EKind::Linen)});
	UStaticMesh* Model = Files.Num() > 1 ? FCataclysmReadyAssets::Get<UStaticMesh>(*Files[0]) : nullptr;
	UMaterialInterface* Material = Files.Num() > 1 ? FCataclysmReadyAssets::Get<UMaterialInterface>(*Files[1]) : nullptr;
	if (!Model || !Material)
	{
		return false;
	}
	UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
	Part->SetupAttachment(GetRootComponent());
	Part->SetStaticMesh(Model);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(false);
	Part->SetAffectDistanceFieldLighting(false);
	Part->SetAffectDynamicIndirectLighting(false);
	Part->SetNumCustomDataFloats(ACataclysmModelLook::NumbersEach);
	for (int32 Slot = 0; Slot < FMath::Max(1, Part->GetNumMaterials()); ++Slot)
	{
		// THE MATERIAL ITSELF: its own `BornAt` is nought, so that each strip is told by the world's clock when it came.
		Part->SetMaterial(Slot, Material);
	}
	Part->RegisterComponent();
	Drawn[Which] = Part;
	return true;
}

int32 ACataclysmDeathWorn::FreeSlot(EKind Kind)
{
	const int32 Which = static_cast<int32>(Kind);
	int32 Slot = Taken[Which].Find(false);
	if (Slot == INDEX_NONE)
	{
		// ONE MORE THAN EVER BEFORE. A free one is used again and none is ever removed, because removing one renumbers the others.
		const FTransform Nowhere(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
		Slot = Drawn[Which]->AddInstance(Nowhere, /*bWorldSpace=*/true);
		Places[Which].Add(Nowhere);
		Taken[Which].Add(false);
	}
	Taken[Which][Slot] = true;
	return Slot;
}

FTransform ACataclysmDeathWorn::PlaceOf(const ACharacter& Body, EKind Kind, bool bLeft)
{
	const float Half = Body.GetSimpleCollisionHalfHeight();
	if (Kind == EKind::Frost)
	{
		return FTransform(FCataclysmBodySlide::SeenAt(Body) - FVector(0.0, 0.0, Half));
	}
	const USkeletalMeshComponent* Mesh = Body.GetMesh();
	const FName Elbow = FCataclysmBodyBones::Find(Mesh, bLeft ? ECataclysmBodyPart::LeftForearm : ECataclysmBodyPart::RightForearm);
	const FName Hand = FCataclysmBodyBones::Find(Mesh, bLeft ? ECataclysmBodyPart::LeftHand : ECataclysmBodyPart::RightHand);
	if (!Elbow.IsNone() && !Hand.IsNone())
	{
		const FVector From = Mesh->GetBoneLocation(Elbow);
		const FVector To = Mesh->GetBoneLocation(Hand);
		return FTransform((To - From).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), (From + To) * 0.5);
	}
	return FTransform(Body.GetActorForwardVector().ToOrientationQuat(), FCataclysmBodySlide::SeenAt(Body) + FVector(0.0, 0.0, Half * 0.24)
		+ Body.GetActorRightVector() * Body.GetSimpleCollisionRadius() * (bLeft ? -0.9 : 0.9));
}

const ACataclysmDeathWorn::FWorn* ACataclysmDeathWorn::Its(const AActor& Enemy, EKind Kind) const
{
	return Worn.FindByPredicate([&Enemy, Kind](const FWorn& One) { return One.Kind == Kind && !One.bEnding && One.Body.Get() == &Enemy; });
}

void ACataclysmDeathWorn::Put(const ACharacter& Enemy, EKind Kind, float Seconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const double EndsAt = Seconds > 0.0f ? Now + FMath::Max(Seconds - ClosingSeconds, 0.01f) : CataclysmDeathWornFile::Never;
	const bool bWhileWeakened = Kind == EKind::Linen && Seconds <= 0.0f;
	if (const FWorn* There = Its(Enemy, Kind))
	{
		// THE LONGER OF THE TWO, and nothing opens again.
		FWorn& One = Worn[static_cast<int32>(There - Worn.GetData())];
		One.EndsAt = FMath::Max(One.EndsAt, EndsAt);
		One.bWhileWeakened |= bWhileWeakened;
		return;
	}
	if (!MakeSureItIsThere(Kind))
	{
		return;
	}
	FWorn& One = Worn.AddDefaulted_GetRef();
	One.Body = &Enemy;
	One.Kind = Kind;
	One.CameAt = Now;
	One.EndsAt = EndsAt;
	One.bWhileWeakened = bWhileWeakened;
	One.bWasDead = UCataclysmSkillEffects::IsDead(&Enemy);
	Begin(One);
	SetActorTickEnabled(true);
}

void ACataclysmDeathWorn::Begin(FWorn& One)
{
	const int32 Which = static_cast<int32>(One.Kind);
	const ACharacter& Body = *One.Body;
	const float High = Body.GetSimpleCollisionHalfHeight() * 2.0f;
	const bool bLinen = One.Kind == EKind::Linen;
	const float Wide = FMath::Clamp(Body.GetSimpleCollisionRadius() * 3.6f, 90.0f, 320.0f);
	for (int32 Part = 0; Part < (bLinen ? 2 : 1); ++Part)
	{
		const int32 Slot = One.Slots[Part] = FreeSlot(One.Kind);
		// WHEN IT CAME by the world's clock, for how long, its own number, how long and wide it is, what it is, and that nothing is dissolved.
		const float Told[] = {static_cast<float>(One.CameAt), 0.0f, FMath::FRand(), bLinen ? FCataclysmDeathSigns::LinenLongFor(High) : Wide,
							  bLinen ? FCataclysmDeathSigns::LinenWideFor(High) : Wide, bLinen ? 0.0f : CataclysmDeathWornFile::Hoarfrost, 0.0f};
		static_assert(UE_ARRAY_COUNT(Told) == ACataclysmModelLook::NumbersEach);
		Drawn[Which]->SetCustomData(Slot, MakeArrayView(Told), /*bMarkRenderStateDirty=*/true);
		Places[Which][Slot] = PlaceOf(Body, One.Kind, Part == 0);
		Drawn[Which]->UpdateInstanceTransform(Slot, Places[Which][Slot], /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
	}
}

void ACataclysmDeathWorn::BeginToEnd(FWorn& One, double Now)
{
	if (One.bEnding)
	{
		return;
	}
	One.bEnding = true;
	One.EndsAt = Now;
	for (const int32 Slot : One.Slots)
	{
		if (Slot != INDEX_NONE)
		{
			Drawn[static_cast<int32>(One.Kind)]->SetCustomDataValue(Slot, CataclysmDeathWornFile::HowLong,
				static_cast<float>(Now - One.CameAt) + ClosingSeconds, /*bMarkRenderStateDirty=*/true);
		}
	}
}

void ACataclysmDeathWorn::PutLinenOn(const ACharacter& Enemy, float Seconds)
{
	Put(Enemy, EKind::Linen, Seconds);
}

void ACataclysmDeathWorn::PutFrostUnder(const ACharacter& Enemy, float Seconds)
{
	Put(Enemy, EKind::Frost, Seconds);
}

void ACataclysmDeathWorn::TakeOff(const AActor& Enemy, EKind Kind)
{
	if (const FWorn* There = Its(Enemy, Kind))
	{
		BeginToEnd(Worn[static_cast<int32>(There - Worn.GetData())], GetWorld()->GetTimeSeconds());
	}
}

void ACataclysmDeathWorn::TakeLinenOff(const AActor& Enemy)
{
	TakeOff(Enemy, EKind::Linen);
}

void ACataclysmDeathWorn::TakeFrostOff(const AActor& Enemy)
{
	TakeOff(Enemy, EKind::Frost);
}

bool ACataclysmDeathWorn::WearsLinen(const AActor& Enemy) const
{
	return Its(Enemy, EKind::Linen) != nullptr;
}

bool ACataclysmDeathWorn::HasFrost(const AActor& Enemy) const
{
	return Its(Enemy, EKind::Frost) != nullptr;
}

void ACataclysmDeathWorn::KeepWhile(const AActor& Enemy, FName Sign, const FGameplayTag& Tag, TFunction<void()> AtTheEnd)
{
	const auto IsThisSign = [Sign](const FKept& One) { return One.Sign == Sign; };
	if (!IsKept(Enemy, Sign) && Kept.FilterByPredicate(IsThisSign).Num() >= ACataclysmModelLook::MostEnemies)
	{
		// THE LIST IS IN THE ORDER THEY CAME.
		const int32 Oldest = Kept.IndexOfByPredicate(IsThisSign);
		const FKept Goes = MoveTemp(Kept[Oldest]);
		Kept.RemoveAt(Oldest);
		if (Goes.Body.IsValid())
		{
			Goes.AtTheEnd();
		}
	}
	FKept* There = Kept.FindByPredicate([&](const FKept& One) { return One.Sign == Sign && One.Body.Get() == &Enemy; });
	FKept& One = There ? *There : Kept.AddDefaulted_GetRef();
	One.Body = &Enemy;
	One.Sign = Sign;
	One.Tag = Tag;
	One.AtTheEnd = MoveTemp(AtTheEnd);
	if (!GetWorldTimerManager().IsTimerActive(Asking))
	{
		// THE FIRST TIME AFTER AS LONG, because a condition may be laid just after its blow is drawn.
		GetWorldTimerManager().SetTimer(Asking, this, &ACataclysmDeathWorn::AskWhatIsKept, CataclysmDeathWornFile::AskEverySeconds, /*bLoop=*/true);
	}
}

bool ACataclysmDeathWorn::IsKept(const AActor& Enemy, FName Sign) const
{
	return Kept.ContainsByPredicate([&](const FKept& One) { return One.Sign == Sign && One.Body.Get() == &Enemy; });
}

void ACataclysmDeathWorn::AskWhatIsKept()
{
	// TAKEN OFF THE LIST FIRST AND TOLD AFTER, because what one does at its end may ask for another.
	TArray<TFunction<void()>> Over;
	for (int32 Index = Kept.Num() - 1; Index >= 0; --Index)
	{
		const AActor* Body = Kept[Index].Body.Get();
		if (Body && !UCataclysmSkillEffects::IsDead(Body) && UCataclysmSkillEffects::HasTag(Body, Kept[Index].Tag))
		{
			continue;
		}
		if (Body)
		{
			Over.Add(MoveTemp(Kept[Index].AtTheEnd));
		}
		Kept.RemoveAt(Index);
	}
	for (const TFunction<void()>& Do : Over)
	{
		Do();
	}
	if (Kept.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(Asking);
	}
}

int32 ACataclysmDeathWorn::Moving() const
{
	int32 Count = 0;
	for (const FWorn& One : Worn)
	{
		Count += One.bEnding ? 0 : One.Kind == EKind::Linen ? 2 : 1;
	}
	return Count;
}

void ACataclysmDeathWorn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	SinceAsked += DeltaSeconds;
	const bool bAsks = SinceAsked >= CataclysmDeathWornFile::AskEverySeconds;
	if (bAsks)
	{
		SinceAsked = 0.0f;
	}
	bool bMoved[2] = {false, false};
	for (int32 Index = Worn.Num() - 1; Index >= 0; --Index)
	{
		FWorn& One = Worn[Index];
		const int32 Which = static_cast<int32>(One.Kind);
		const ACharacter* Body = One.Body.Get();
		if (!One.bEnding && (!Body || Now >= One.EndsAt || (!One.bWasDead && UCataclysmSkillEffects::IsDead(Body))
			|| (bAsks && One.bWhileWeakened && One.EndsAt >= CataclysmDeathWornFile::Never && !UCataclysmSkillEffects::HasTag(Body, UCataclysmDebuffs::WeakenTag()))))
		{
			BeginToEnd(One, Now);
		}
		if (One.bEnding && Now >= One.EndsAt + ClosingSeconds)
		{
			for (const int32 Slot : One.Slots)
			{
				if (Slot != INDEX_NONE)
				{
					Places[Which][Slot].SetScale3D(FVector::ZeroVector);
					Taken[Which][Slot] = false;
					bMoved[Which] = true;
				}
			}
			Worn.RemoveAtSwap(Index);
			continue;
		}
		// IT LETS GO AS IT ENDS and stays where it hung; the material lets it fall.
		if (One.bEnding || !Body)
		{
			continue;
		}
		for (int32 Part = 0; Part < 2; ++Part)
		{
			if (One.Slots[Part] != INDEX_NONE)
			{
				FTransform& Place = Places[Which][One.Slots[Part]];
				Place = PlaceOf(*Body, One.Kind, Part == 0);
				Place.SetScale3D(Body->IsHidden() ? FVector::ZeroVector : FVector::OneVector);
				bMoved[Which] = true;
			}
		}
	}
	for (int32 Which = 0; Which < 2; ++Which)
	{
		if (bMoved[Which] && Drawn[Which])
		{
			Drawn[Which]->BatchUpdateInstancesTransforms(0, Places[Which], /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/false);
		}
	}
	if (Worn.IsEmpty())
	{
		SetActorTickEnabled(false);
	}
}
