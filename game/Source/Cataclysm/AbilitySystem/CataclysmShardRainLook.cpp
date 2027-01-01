// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmShardRainLook.h"

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Algo/Count.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

const TCHAR* const FCataclysmShardRainLook::SkillRow = TEXT("Void_Staff_Special");
const TCHAR* const FCataclysmShardRainLook::Model = TEXT("/Game/Effects/Meshes/SM_Void_Glass.SM_Void_Glass");
const TCHAR* const FCataclysmShardRainLook::Material = TEXT("/Game/Effects/Materials/M_Void_Glass.M_Void_Glass");

namespace CataclysmShardRainLookFile
{
	using EMoment = ECataclysmVisualMoment;
	using EPart = ECataclysmBodyPart;

	/**
	 * WHERE THEY STICK, one after another, so that three in one enemy stand apart: how far up its trunk, from between the hips to between the shoulders, and how far
	 * to its side, of half its width. IN THE BODY THAT IS SEEN: by its bones and not by its capsule, which is much wider (2026-12-30, three hung in the air under a coat).
	 */
	struct FSite
	{
		double Up;
		double Side;
	};
	constexpr FSite Sites[] = {{0.80, 0.35}, {0.35, -0.45}, {0.62, -0.10}, {0.98, -0.60}, {0.12, 0.35}, {0.50, 0.65}};
	/** From the middle of an upright trunk to its breast, of half its width; and from the line of a level one up to its back, of its length. */
	constexpr double SkinOfHalfWide = 0.75, BackOfLong = 0.36;

	/** THE FAN BEHIND THE SHOULDER: how far each leans out from upright, in degrees, away from the head, and how much farther out it stands. No two alike. */
	struct FStandsInTheFan
	{
		double Leans;
		double FartherCm;
	};
	constexpr FStandsInTheFan Fan[FCataclysmShardRainLook::MostWaiting] = {{-26.0, 4.0}, {12.0, 13.0}, {47.0, 0.0}, {-7.0, 20.0}, {30.0, 5.0}, {66.0, 14.0}};

	/**
	 * WHERE THE HELD ONES GATHER: no ring of equal things (the owner, 2026-12-24), but shards that hang at the shoulders and behind the back. How far round from
	 * ahead in degrees, more than nought to the left; how far out; how high over the body's middle; how large; and how far it leans out from upright, in degrees.
	 * In the order they come.
	 */
	struct FHangs
	{
		double Round;
		double OutCm;
		double HighCm;
		float Big;
		double Leans;
	};
	constexpr FHangs Hangs[] = {{148.0, 60.0, 64.0, 1.10f, 24.0},  {-122.0, 72.0, 40.0, 0.84f, 52.0}, {176.0, 90.0, 102.0, 0.76f, 8.0}, {102.0, 64.0, 86.0, 1.26f, 38.0},
								{-164.0, 66.0, 8.0, 1.00f, 66.0}, {-90.0, 84.0, 82.0, 0.70f, 20.0},	{126.0, 104.0, 18.0, 0.90f, 74.0}, {-144.0, 98.0, 122.0, 1.36f, 30.0}};

	int32 ShapeOf(int32 Number)
	{
		return (Number + Number / FCataclysmShardRainLook::MostWaiting) % FCataclysmShardRainLook::Shapes;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		return SkillRow == FName(FCataclysmShardRainLook::SkillRow)
			&& (!Moment.IsSet() || *Moment == EMoment::Shoulders || *Moment == EMoment::Flight || *Moment == EMoment::Hit || *Moment == EMoment::Gathers);
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		return Has(SkillRow, {}) ? TArray<FString>{FCataclysmShardRainLook::Model, FCataclysmShardRainLook::Material} : TArray<FString>();
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		if (Moment == EMoment::Gathers && Has(SkillRow, Moment))
		{
			if (ACataclysmShardRain* Its = ACataclysmShardRain::Of(User))
			{
				Its->Gather(Place.HowMany, Place.bLetsGo);
			}
			return;
		}
		if (Moment != EMoment::Hit || !Has(SkillRow, Moment) || !Place.Body)
		{
			return;
		}
		if (ACataclysmShardRain* Its = ACataclysmShardRain::Of(User))
		{
			Its->Strikes(*const_cast<AActor*>(Place.Body), Place.Toward - Place.At);
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		const bool bAsked = Has(SkillRow, Moment) && (Moment == EMoment::Shoulders || (Moment == EMoment::Flight && On));
		ACataclysmShardRain* Its = bAsked ? ACataclysmShardRain::Of(User) : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		if (Moment == EMoment::Shoulders)
		{
			Its->BeginRising();
			return Its;
		}
		// WHAT A TRAP OR A GADGET LOOSES sets off from there.
		constexpr double AtTheUserCm = 40.0;
		Its->Flies(*On, !Place.bFromADevice && FVector::DistSquared2D(On->GetComponentLocation(), User.GetActorLocation()) < FMath::Square(AtTheUserCm));
		return Its;
	}

	bool End(AActor& Shown)
	{
		// WHAT FLIES ENDS WITH ITS SHOT, so this is only ever the end of those that come up.
		ACataclysmShardRain* Its = Cast<ACataclysmShardRain>(&Shown);
		if (Its)
		{
			Its->StopRising();
		}
		return Its != nullptr;
	}

	/** From the floor to the game's camera, which looks down by 60 degrees. */
	FVector UpToTheCamera(const UWorld& World)
	{
		return FCataclysmVoidForms::TowardTheCamera(World) * 0.5 + FVector::UpVector * 0.866;
	}

	/** Its +X along this way, rolled about it. */
	FQuat Along(const FVector& Way, float RolledDegrees)
	{
		return Way.ToOrientationQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(RolledDegrees));
	}
}

const FCataclysmOtherLook FCataclysmShardRainLook::Look = {&CataclysmShardRainLookFile::Has, &CataclysmShardRainLookFile::FilesOf, &CataclysmShardRainLookFile::Play,
														   &CataclysmShardRainLookFile::Begin, &CataclysmShardRainLookFile::End};

int32 FCataclysmShardRainLook::WaitingFor(float EverySeconds)
{
	// AND ONE MORE, because the first of them may go the moment after another came up.
	const float ComeAndGo = SeenAtLeastSeconds + ACataclysmShardRain::ComesUpSeconds * 0.5f;
	return FMath::Clamp(FMath::CeilToInt32(ComeAndGo / FMath::Max(EverySeconds, 0.01f)) + 1, LeastWaiting, MostWaiting);
}

FCataclysmShardRainLook::FRoom FCataclysmShardRainLook::RoomFor(TConstArrayView<float> AgesInSeconds)
{
	if (AgesInSeconds.ContainsByPredicate([](float Age) { return Age < 0.001f; }))
	{
		return {false, INDEX_NONE};
	}
	if (AgesInSeconds.Num() < MostInOne)
	{
		return {};
	}
	int32 Oldest = 0;
	for (int32 Index = 1; Index < AgesInSeconds.Num(); ++Index)
	{
		Oldest = AgesInSeconds[Index] > AgesInSeconds[Oldest] ? Index : Oldest;
	}
	return AgesInSeconds[Oldest] >= StaysAtLeastSeconds ? FRoom{true, Oldest} : FRoom{false, INDEX_NONE};
}

ACataclysmShardRain::ACataclysmShardRain()
{
	PrimaryActorTick.bCanEverTick = true;
	// AFTER THE BODIES HAVE MOVED, or a piece would lag behind the one it is in.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Glass = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Glass"));
	Glass->SetupAttachment(GetRootComponent());
	// ONLY A LOOK, as `UCataclysmModelLookStore::Make` says it.
	Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glass->SetGenerateOverlapEvents(false);
	Glass->SetCanEverAffectNavigation(false);
	Glass->SetCastShadow(false);
	Glass->SetAffectDistanceFieldLighting(false);
	Glass->SetAffectDynamicIndirectLighting(false);
	Glass->SetNumCustomDataFloats(NumbersEach);
	Glass->SetHasPerInstancePrevTransforms(true);
}

ACataclysmShardRain* ACataclysmShardRain::Of(const AActor& User)
{
	static TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmShardRain>> All;
	for (auto It = All.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (const TWeakObjectPtr<ACataclysmShardRain>* Known = All.Find(&User); Known && !Known->Get()->IsActorBeingDestroyed())
	{
		return Known->Get();
	}
	UWorld* World = User.GetWorld();
	UStaticMesh* Mesh = FCataclysmReadyAssets::Get<UStaticMesh>(FCataclysmShardRainLook::Model);
	UMaterialInterface* Look = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmShardRainLook::Material);
	if (!World || !Mesh || !Look)
	{
		return nullptr;
	}
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmShardRain* Made = World->SpawnActor<ACataclysmShardRain>(User.GetActorLocation(), FRotator::ZeroRotator, Asked);
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Glass->SetStaticMesh(Mesh);
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Look, Made->Glass);
	FLinearColor Primary;
	FLinearColor Secondary;
	if (Paint && UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary))
	{
		Paint->SetVectorParameterValue(TEXT("Violet"), Primary);
	}
	Made->Glass->SetMaterial(0, Paint);
	All.Add(&User, Made);
	return Made;
}

int32 ACataclysmShardRain::StuckIn(const AActor& Body) const
{
	return static_cast<int32>(Algo::CountIf(Stuck, [&Body](const FStuck& One) { return One.Body == &Body; }));
}

TOptional<FVector> ACataclysmShardRain::FirstFlyingAt() const
{
	return Flying.IsEmpty() ? TOptional<FVector>() : TOptional<FVector>(Flying[0].Was);
}

void ACataclysmShardRain::BeginRising()
{
	if (Uses++ == 0)
	{
		ThrewAt = -1.0;
		EverySeconds = FirstEverySeconds;
	}
}

void ACataclysmShardRain::StopRising()
{
	Uses = FMath::Max(Uses - 1, 0);
	if (Uses > 0)
	{
		return;
	}
	// THOSE THAT STAND THERE FALL AND BREAK.
	const AActor* Whose = User.Get();
	const double Floor = Whose ? Whose->GetActorLocation().Z - Whose->GetSimpleCollisionHalfHeight() : -UE_BIG_NUMBER;
	for (const FWaiting& One : Waiting)
	{
		if (One.Was)
		{
			Fall(*One.Was, FVector::ZeroVector, 1.0f, One.Number, Floor);
		}
	}
	Waiting.Reset();
}

bool ACataclysmShardRain::BehindTheShoulder(int32 Number, FTransform& Out) const
{
	using namespace CataclysmShardRainLookFile;
	const AActor* Whose = User.Get();
	if (!Whose)
	{
		return false;
	}
	const FVector Ahead = Whose->GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Left = Ahead ^ FVector::UpVector;
	// THE LEFT ONE, over which the free hand sends them.
	FVector Shoulder = FCataclysmBodySlide::SeenAt(*Whose) + FVector(0.0, 0.0, Whose->GetSimpleCollisionHalfHeight() * 0.55) + Left * 18.0;
	const ACharacter* Body = Cast<ACharacter>(Whose);
	const USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
	if (const FName Bone = FCataclysmBodyBones::Find(Mesh, EPart::LeftUpperArm); !Bone.IsNone())
	{
		Shoulder = Mesh->GetSocketLocation(Bone);
	}
	const FStandsInTheFan& Stands = Fan[Number % UE_ARRAY_COUNT(Fan)];
	const double Leans = FMath::DegreesToRadians(Stands.Leans);
	const FVector Way = (FVector::UpVector * FMath::Cos(Leans) + Left * FMath::Sin(Leans) - Ahead * 0.22).GetSafeNormal();
	const FVector At = Shoulder - Ahead * 30.0 + Left * 4.0 + Way * (DrawnLong * 50.0 + 6.0 + Stands.FartherCm);
	// ITS FLAT SIDE TO THE CAMERA, more or less, or one in three would be seen from its thin edge.
	const FQuat Lay = FRotationMatrix::MakeFromXZ(Way, UpToTheCamera(*GetWorld())).ToQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(35.0 * FMath::Sin(Number * 2.4)));
	Out = FTransform(Lay, At);
	return true;
}

TArray<FTransform> ACataclysmShardRain::GatheredAt() const
{
	TArray<FTransform> All;
	for (const FGathered& One : Gathered)
	{
		if (One.Was)
		{
			All.Add(*One.Was);
		}
	}
	return All;
}

void ACataclysmShardRain::Gather(int32 HowMany, bool bLetsGo)
{
	using namespace CataclysmShardRainLookFile;
	bLetsThemGo = bLetsGo;
	const AActor* const Whose = User.Get();
	if (Gathered.IsEmpty() && Whose)
	{
		GatheredYaw = Whose->GetActorRotation().Yaw;
	}
	// THOSE THAT ARE HELD NO LONGER AND WERE NOT LOOSED fall and break, as what stands behind the shoulder does.
	const double Floor = Whose ? Whose->GetActorLocation().Z - Whose->GetSimpleCollisionHalfHeight() : -UE_BIG_NUMBER;
	while (Gathered.Num() > FMath::Max(HowMany, 0))
	{
		if (const FGathered& Falls = Gathered[0]; Falls.Was)
		{
			Fall(*Falls.Was, FVector::ZeroVector, Hangs[Falls.Place].Big, Falls.Number, Floor);
		}
		Gathered.RemoveAt(0);
	}
	for (const int32 Most = FMath::Min(HowMany, static_cast<int32>(UE_ARRAY_COUNT(Hangs))); Gathered.Num() < Most;)
	{
		int32 Free = 0;
		while (Gathered.ContainsByPredicate([Free](const FGathered& Each) { return Each.Place == Free; }))
		{
			++Free;
		}
		FGathered& One = Gathered.AddDefaulted_GetRef();
		One.Number = NextNumber++;
		One.Place = Free;
		One.From = GetWorld()->GetTimeSeconds();
	}
}

void ACataclysmShardRain::ShowTheGathered(double Now, float DeltaSeconds)
{
	using namespace CataclysmShardRainLookFile;
	const AActor* const Whose = User.Get();
	if (Gathered.IsEmpty())
	{
		return;
	}
	if (!Whose || UCataclysmSkillEffects::IsDead(Whose))
	{
		Gather(0);
		return;
	}
	// THEY COME AFTER A BODY THAT TURNS and do not turn with it as if they were nailed to it. WHERE IT GOES THEY GO, in every frame.
	GatheredYaw += FMath::FindDeltaAngleDegrees(GatheredYaw, static_cast<double>(Whose->GetActorRotation().Yaw)) * (1.0 - FMath::Exp(-DeltaSeconds / GatheredLagsSeconds));
	if (Whose->IsHidden())
	{
		return;
	}
	const FVector Middle = FCataclysmBodySlide::SeenAt(*Whose);
	for (FGathered& One : Gathered)
	{
		const FHangs& Its = Hangs[One.Place];
		const float Up = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(static_cast<float>(Now - One.From + 0.02) / ComesUpSeconds, 0.0f, 1.0f), 2.0f);
		// EACH DRIFTS ROUND A LITTLE AND BACK in its own time, rises and sinks, and turns slowly about its long axis, one this way and the next the other.
		const double Drifts = 13.0 * FMath::Sin(Now * (0.55 + 0.07 * One.Place) + One.Place * 1.9);
		const FVector Out = FRotator(0.0, GatheredYaw - Its.Round + Drifts, 0.0).Vector();
		const double Leans = FMath::DegreesToRadians(Its.Leans);
		const FVector Way = FVector::UpVector * FMath::Cos(Leans) + Out * FMath::Sin(Leans);
		const FVector At = Middle + Out * (Its.OutCm + 55.0 * (1.0 - Up)) + FVector(0.0, 0.0, Its.HighCm + 5.0 * FMath::Sin(Now * 1.7 + One.Place * 2.3));
		const float Turned = static_cast<float>(One.Place * 77.0 + Now * (One.Place % 2 ? 38.0 : -31.0));
		const FTransform Stands(Along(Way, Turned), At);
		const FVector Moved = One.Was ? At - One.Was->GetLocation() : FVector::ZeroVector;
		One.Was = Stands;
		Write(At, Moved, Stands.GetRotation(), DrawnLong * Its.Big * Up, DrawnWide * Its.Big * Up, One.Number, 0.0f, 1.0f - Up);
	}
}

void ACataclysmShardRain::PullOutOfTheDead(FFlying& One, double Now)
{
	// IN THE FRAME ITS BLOW FELL, or nearly: not out of one that it went through and that died of something else.
	constexpr double JustNowSeconds = 0.15;
	const int32 In = Stuck.IndexOfByPredicate([&One, Now](const FStuck& Each)
	{
		return Each.Number == One.Number && Now - Each.At < JustNowSeconds && Each.Body.IsValid() && UCataclysmSkillEffects::IsDead(Each.Body.Get());
	});
	if (In == INDEX_NONE)
	{
		return;
	}
	const FTransform Was = Stuck[In].Seen;
	One.From = Was.GetLocation();
	One.Lay = Was.GetRotation();
	One.Was = One.From;
	One.Big = Stuck[In].Big;
	One.At = Now;
	One.bSetsOff = true;
	One.bPullsOut = true;
	// FROM NOW ON IT HAS STRUCK NOBODY: where its way ends on no enemy it breaks.
	One.bStruck = false;
	Stuck.RemoveAt(In);
	Break(One.From, -One.Lay.GetForwardVector(), 6);
}

void ACataclysmShardRain::Flies(USceneComponent& Shot, bool bFromTheUser)
{
	const double Now = GetWorld()->GetTimeSeconds();
	FFlying& One = Flying.AddDefaulted_GetRef();
	One.Shot = &Shot;
	One.At = Now;
	One.Was = Shot.GetComponentLocation();
	const ACataclysmProjectile* Its = Cast<ACataclysmProjectile>(Shot.GetOwner());
	One.Way = (Its ? Its->TravelDirection() : Shot.GetForwardVector()).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	// THE GATHERED ONE THAT HANGS NEAREST to where its shot begins, AS THEY ARE LET GO AND NOT BEFORE: a copy of the skill, made by a row or by a shadow, looses shots
	// of its own while the user still holds them.
	int32 Nearest = INDEX_NONE;
	for (int32 Index = 0; bLetsThemGo && Index < Gathered.Num(); ++Index)
	{
		if (Gathered[Index].Was && (Nearest == INDEX_NONE || FVector::DistSquared2D(Gathered[Index].Was->GetLocation(), One.Was)
																 < FVector::DistSquared2D(Gathered[Nearest].Was->GetLocation(), One.Was)))
		{
			Nearest = Index;
		}
	}
	if (Nearest != INDEX_NONE)
	{
		const FGathered& Hung = Gathered[Nearest];
		One.Number = Hung.Number;
		One.From = Hung.Was->GetLocation();
		One.Lay = Hung.Was->GetRotation();
		One.Big = CataclysmShardRainLookFile::Hangs[Hung.Place].Big;
		One.Was = One.From;
		One.bSetsOff = true;
		Gathered.RemoveAt(Nearest);
		return;
	}
	if (!bFromTheUser)
	{
		One.Number = NextNumber++;
		return;
	}
	// THE ONE THAT HAS WAITED LONGEST, from where it is seen. With more loosed than wait there the rest come from their places in the fan.
	FTransform Waited;
	bool bWaited = false;
	if (!Waiting.IsEmpty() && Waiting[0].Was)
	{
		One.Number = Waiting[0].Number;
		Waited = *Waiting[0].Was;
		bWaited = true;
		Waiting.RemoveAt(0);
	}
	else
	{
		One.Number = NextNumber++;
		bWaited = BehindTheShoulder(One.Number, Waited);
	}
	if (bWaited)
	{
		One.bSetsOff = true;
		One.From = Waited.GetLocation();
		One.Lay = Waited.GetRotation();
		One.Was = One.From;
	}
	// SEVERAL LOOSED TOGETHER say nothing about the time between two throws.
	if (ThrewAt >= 0.0 && Now - ThrewAt > 0.01)
	{
		EverySeconds = FMath::Clamp(static_cast<float>(Now - ThrewAt), 0.04f, 0.5f);
	}
	ThrewAt = Now;
}

void ACataclysmShardRain::Strikes(AActor& Body, const FVector& Way)
{
	using namespace CataclysmShardRainLookFile;
	const double Now = GetWorld()->GetTimeSeconds();
	FVector Flew = Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Middle = FCataclysmBodySlide::SeenAt(Body);
	// THE ONE THAT STRUCK IS THE NEAREST IN THE AIR. It does not break when its shot ends here, and one that pierces flies on.
	FFlying* Nearest = nullptr;
	for (FFlying& One : Flying)
	{
		const USceneComponent* Shot = One.Shot.Get();
		const double Off = FVector::Dist2D(Shot ? Shot->GetComponentLocation() : One.Was, Middle);
		const USceneComponent* Best = Nearest ? Nearest->Shot.Get() : nullptr;
		if (Off < Body.GetSimpleCollisionRadius() + 250.0 && (!Nearest || Off < FVector::Dist2D(Best ? Best->GetComponentLocation() : Nearest->Was, Middle)))
		{
			Nearest = &One;
		}
	}
	if (Nearest)
	{
		Nearest->bStruck = true;
		Flew = Nearest->Way;
	}

	const double Radius = FMath::Max(20.0, static_cast<double>(Body.GetSimpleCollisionRadius()));
	const double Height = FMath::Max(80.0, 2.0 * Body.GetSimpleCollisionHalfHeight());
	TArray<float> Ages;
	TArray<int32> Its;
	for (int32 Index = 0; Index < Stuck.Num(); ++Index)
	{
		if (Stuck[Index].Body == &Body)
		{
			Its.Add(Index);
			Ages.Add(static_cast<float>(Now - Stuck[Index].At));
		}
	}
	const FCataclysmShardRainLook::FRoom Room = FCataclysmShardRainLook::RoomFor(Ages);
	if (!Room.bSticks)
	{
		const FVector Off = Middle - Flew * Radius * 0.5 + FVector(0.0, 0.0, Height * 0.15);
		Break(Off, -Flew, 3);
		Flashes.Add({Off, FMath::FRand() * 360.0f, Now});
		return;
	}
	// WHERE NONE OF THE OTHERS IS.
	TArray<int32> Taken;
	for (int32 Index = 0; Index < Its.Num(); ++Index)
	{
		if (Index != Room.FallsOut)
		{
			Taken.Add(Stuck[Its[Index]].Site);
		}
	}
	int32 Site = Struck++ % UE_ARRAY_COUNT(Sites);
	while (Taken.Contains(Site))
	{
		Site = (Site + 1) % UE_ARRAY_COUNT(Sites);
	}
	if (Room.FallsOut != INDEX_NONE)
	{
		const int32 Oldest = Its[Room.FallsOut];
		FallOut(Stuck[Oldest]);
		Stuck.RemoveAt(Oldest);
	}
	else if (Stuck.Num() >= FCataclysmShardRainLook::MostStuck)
	{
		// THEY LIE IN THE ORDER THEY CAME.
		FallOut(Stuck[0]);
		Stuck.RemoveAt(0);
	}

	FStuck One;
	One.Body = &Body;
	One.At = Now;
	One.Site = Site;
	// THE SAME PIECE THAT FLEW.
	One.Number = Nearest ? Nearest->Number : NextNumber++;
	One.Big = static_cast<float>(FMath::Clamp(Height / 180.0, 0.9, 1.5));
	One.FloorCm = Middle.Z - 0.5 * Height;
	// THE WAY IT CAME, from a little above, and each a little its own way. One that struck the side the camera does not see is moved round until it is seen.
	FVector In = Flew.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).RotateAngleAxis(FMath::FRandRange(-20.0f, 20.0f), FVector::UpVector);
	const FVector Camera = FCataclysmVoidForms::TowardTheCamera(*GetWorld());
	if (const double Seen = -(In | Camera); Seen < 0.25)
	{
		In = (In - Camera * (0.35 - Seen)).GetSafeNormal2D(UE_SMALL_NUMBER, -Camera);
	}
	const FSite& There = Sites[Site];
	const ACharacter* Character = Cast<ACharacter>(&Body);
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(Body);
	FVector Skin;
	if (Trunk && Mesh)
	{
		const FVector Line = Trunk->Hips + Trunk->Along * Trunk->LongCm * There.Up;
		if (Trunk->bLevel)
		{
			// INTO THE BACK of one that goes on four legs, which is on top.
			In = (In - FVector::UpVector * 2.0).GetSafeNormal();
			Skin = Line + Trunk->Front * BackOfLong * Trunk->LongCm + (Trunk->Along ^ Trunk->Front) * There.Side * 0.5 * Trunk->HalfWideCm;
		}
		else
		{
			const FVector Across = (In ^ FVector::UpVector).GetSafeNormal();
			const double Deep = SkinOfHalfWide * Trunk->HalfWideCm * FMath::Sqrt(1.0 - 0.6 * FMath::Square(There.Side));
			Skin = Line + Across * There.Side * Trunk->HalfWideCm - In * Deep;
			In = (In - FVector::UpVector * FMath::FRandRange(0.35f, 0.75f)).GetSafeNormal();
		}
		FName Bone = FCataclysmBodyBones::Find(Mesh, There.Up > 0.5 ? EPart::Chest : EPart::Hips);
		One.Bone = Bone.IsNone() ? FCataclysmBodyBones::Find(Mesh, EPart::Hips) : Bone;
		One.On = Mesh;
	}
	else
	{
		// A BODY WITHOUT SUCH BONES: by its size.
		In = (In - FVector::UpVector * FMath::FRandRange(0.35f, 0.75f)).GetSafeNormal();
		Skin = Middle + FVector(0.0, 0.0, Height * (0.30 * There.Up - 0.05)) - In * Radius * 0.55;
		One.On = FCataclysmBodySlide::HangsOn(Body);
	}
	USceneComponent* On = One.On.Get();
	if (!On)
	{
		return;
	}
	const FQuat Lay = Along(In, FMath::FRand() * 360.0f);
	One.Seen = FTransform(Lay, Skin - In * SkinAtCm * DrawnLong * One.Big);
	const FTransform Bones = On->GetSocketTransform(One.Bone);
	One.Place = Bones.InverseTransformPosition(One.Seen.GetLocation());
	One.Lay = Bones.GetRotation().Inverse() * Lay;
	// ITS SHOT WAS HERE BEFORE IT, because it was still being drawn out of the one it killed: it comes the rest of the way.
	constexpr double FarBehindCm = 100.0;
	if (Nearest && Nearest->bPullsOut && Nearest->Shot.IsValid() && FVector::Dist(Nearest->Was, Nearest->Shot->GetComponentLocation()) > FarBehindCm)
	{
		One.ComesFrom = FTransform(Nearest->Lies, Nearest->Was);
	}
	Stuck.Add(One);
	Break(Skin, -In, 7);
	Flashes.Add({Skin, FMath::FRand() * 360.0f, Now});
}

void ACataclysmShardRain::Break(const FVector& At, const FVector& Way, int32 Pieces)
{
	const FVector Out = Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	for (int32 Index = 0; Index < Pieces && Loose.Num() < FCataclysmShardRainLook::MostLoose; ++Index)
	{
		FLoose& One = Loose.AddDefaulted_GetRef();
		One.At = At;
		One.Speed = FMath::VRandCone(Out, 1.0f) * FMath::FRandRange(160.0f, 380.0f) + FVector(0.0, 0.0, 120.0);
		One.Lay = FQuat(FMath::VRand(), FMath::FRand() * UE_TWO_PI);
		One.About = FMath::VRand();
		One.Long = FMath::FRandRange(0.15f, 0.26f);
		One.Wide = FMath::FRandRange(0.28f, 0.45f);
		One.Number = FMath::RandHelper(1000);
		One.From = GetWorld()->GetTimeSeconds();
	}
}

void ACataclysmShardRain::Fall(const FTransform& From, const FVector& Speed, float Big, int32 Number, double FloorCm)
{
	if (Loose.Num() >= FCataclysmShardRainLook::MostLoose)
	{
		return;
	}
	FLoose& Falls = Loose.AddDefaulted_GetRef();
	Falls.At = From.GetLocation();
	Falls.Lay = From.GetRotation();
	Falls.Speed = Speed;
	Falls.About = From.GetRotation().GetRightVector();
	Falls.Long = DrawnLong * Big;
	Falls.Wide = DrawnWide * Big;
	Falls.Number = Number;
	Falls.From = GetWorld()->GetTimeSeconds();
	Falls.bWhole = true;
	Falls.FloorCm = FloorCm;
}

void ACataclysmShardRain::FallOut(const FStuck& One)
{
	// BACK THE WAY IT CAME IN.
	Fall(One.Seen, One.Seen.GetRotation().GetForwardVector() * -90.0, One.Big, One.Number, One.FloorCm);
}

void ACataclysmShardRain::Write(const FVector& At, const FVector& Moved, const FQuat& Lay, float Long, float Wide, int32 Number, float Stick, float Flash, float SeeThrough)
{
	const float Own = FMath::Frac(FMath::Abs(Number) * 0.381966f);
	// BELOW NOUGHT IT IS NO PIECE AT ALL but the flash alone.
	const float Shape = static_cast<float>(Number < 0 ? FCataclysmShardRainLook::Shapes : CataclysmShardRainLookFile::ShapeOf(Number));
	Places.Add(FTransform(Lay, At));
	PlacesBefore.Add(FTransform(Lay, At - Moved));
	Numbers.Append({Long, Wide, Own, Stick, Flash, Shape, SeeThrough});
}

void ACataclysmShardRain::ShowTheWaiting(double Now)
{
	const AActor* Whose = User.Get();
	if (Uses == 0 || !Whose || Whose->IsHidden())
	{
		Waiting.Reset();
		return;
	}
	// A NEW ONE COMES UP WHERE ONE WENT, and at the beginning one after another.
	for (const int32 Most = FCataclysmShardRainLook::WaitingFor(EverySeconds); Waiting.Num() < Most;)
	{
		const double From = Waiting.IsEmpty() ? Now : FMath::Max(Now, Waiting.Last().From + OneAfterAnotherSeconds);
		FWaiting& One = Waiting.AddDefaulted_GetRef();
		One.Number = NextNumber++;
		One.From = From;
	}
	for (FWaiting& One : Waiting)
	{
		FTransform Stands;
		if (Now < One.From || !BehindTheShoulder(One.Number, Stands))
		{
			continue;
		}
		// OUT OF THE DARK BEHIND THE BACK.
		const float Up = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(static_cast<float>(Now - One.From + 0.02) / ComesUpSeconds, 0.0f, 1.0f), 2.0f);
		Stands.AddToTranslation(FVector(0.0, 0.0, FMath::Sin(Now * 4.0 + One.Number * 1.7) * 2.5 * Up - 50.0 * (1.0 - Up)));
		const FVector Moved = One.Was ? Stands.GetLocation() - One.Was->GetLocation() : FVector::ZeroVector;
		One.Was = Stands;
		Write(Stands.GetLocation(), Moved, Stands.GetRotation(), DrawnLong * Up, DrawnWide * Up, One.Number);
	}
}

void ACataclysmShardRain::ShowTheFlying(double Now)
{
	using namespace CataclysmShardRainLookFile;
	for (auto It = Flying.CreateIterator(); It; ++It)
	{
		const USceneComponent* Shot = It->Shot.Get();
		if (!Shot || !Shot->GetOwner() || Shot->GetOwner()->IsActorBeingDestroyed())
		{
			if (!It->bStruck)
			{
				// AT THE END OF ITS WAY OR ON A WALL.
				Break(It->Was, -It->Way, 3);
			}
			It.RemoveCurrent();
			continue;
		}
		const ACataclysmProjectile* Its = Cast<ACataclysmProjectile>(Shot->GetOwner());
		It->Way = (Its ? Its->TravelDirection() : It->Way).GetSafeNormal(UE_SMALL_NUMBER, It->Way);
		// WHAT KILLED AND FLIES ON (`ACataclysmProjectile::FliesOnAfterAKillCm`).
		if (It->bStruck && Its && Its->FliesOnAfterAKillCm > 0.0f)
		{
			PullOutOfTheDead(*It, Now);
		}
		const float Gone = static_cast<float>(Now - It->At) - (It->bPullsOut ? PullsOutSeconds : 0.0f);
		const float On = It->bSetsOff ? FMath::SmoothStep(0.0f, 1.0f, Gone / SetsOffSeconds) : 1.0f;
		const float Out = It->bPullsOut ? FMath::Clamp(Gone / PullsOutSeconds + 1.0f, 0.0f, 1.0f) : 0.0f;
		const FVector Before = It->Was;
		// BACK THE WAY IT WENT IN, slowly at first, and then after its shot.
		It->Was = FMath::Lerp(It->From - It->Lay.GetForwardVector() * (PullsOutCm * Out * Out), Shot->GetComponentLocation(), static_cast<double>(On));
		if (!It->bSetsOff)
		{
			It->Was = Shot->GetComponentLocation();
		}
		const FVector Moved = It->Was - Before;
		It->FlownCm += Moved.Size();
		const FQuat Flies = Along(It->Way, It->Number * 137.0f + static_cast<float>(It->FlownCm / TurnsOnceInCm * 360.0));
		// THE SPLINTERS BEHIND IT are the model's own, so that one piece with its tail is still one.
		const bool bWithATail = Flying.Num() <= FCataclysmShardRainLook::MostWithATail;
		It->Lies = FQuat::Slerp(It->Lay, Flies, On);
		const float Big = FMath::Lerp(It->Big, 1.0f, On);
		Write(It->Was, Moved, It->Lies, DrawnLong * Big, DrawnWide * Big, It->Number, /*Stick=*/bWithATail ? -On : 0.0f, /*Flash=*/FMath::Max(On, Out));
	}
}

void ACataclysmShardRain::ShowTheStuck(double Now)
{
	for (auto It = Stuck.CreateIterator(); It; ++It)
	{
		const AActor* Body = It->Body.Get();
		const USceneComponent* On = It->On.Get();
		const bool bHere = Body && On && !Body->IsActorBeingDestroyed();
		const bool bDead = bHere && UCataclysmSkillEffects::IsDead(Body);
		if (bDead && It->DiedAt < 0.0)
		{
			It->DiedAt = Now;
		}
		const float Age = static_cast<float>(Now - It->At);
		// FOR AS LONG AS IT HAS THE VOID SPLINTER, whoever laid that anew.
		const bool bLost = bDead ? Now > It->DiedAt + StaysInTheDeadSeconds
								 : Age > NotAskedForSeconds && !UCataclysmSkillEffects::HasTag(Body, UCataclysmDebuffs::VoidSplinterTag());
		if (!bHere || bLost)
		{
			// OUT OF THE LIVING it falls; in the dead it is gone by now.
			if (!bDead)
			{
				FallOut(*It);
			}
			It.RemoveCurrent();
			continue;
		}
		const FTransform Bones = On->GetSocketTransform(It->Bone);
		// IT QUIVERS as it goes in.
		const float Quivers = Age < 0.25f ? 0.10f * FMath::Sin(Age * 90.0f) * (1.0f - Age / 0.25f) : 0.0f;
		const FVector Before = It->Seen.GetLocation();
		It->Seen = FTransform(Bones.GetRotation() * It->Lay * FQuat(FVector::UpVector, Quivers), Bones.TransformPosition(It->Place));
		if (It->ComesFrom)
		{
			const float Came = FMath::Clamp(Age / ComesTheRestSeconds, 0.0f, 1.0f);
			It->Seen.Blend(FTransform(*It->ComesFrom), FTransform(It->Seen), Came);
			if (Came >= 1.0f)
			{
				It->ComesFrom.Reset();
			}
		}
		It->FloorCm = FCataclysmBodySlide::SeenAt(*Body).Z - Body->GetSimpleCollisionHalfHeight();
		if (Body->IsHidden())
		{
			continue;
		}
		Write(It->Seen.GetLocation(), It->Seen.GetLocation() - Before, It->Seen.GetRotation(), DrawnLong * It->Big, DrawnWide * It->Big, It->Number, FMath::Min(1.0f, Age / 0.06f), FMath::Max(0.0f, 1.0f - Age / 0.2f),
			  bDead ? FMath::Clamp(static_cast<float>(Now - It->DiedAt) / StaysInTheDeadSeconds * 2.0f - 1.0f, 0.0f, 1.0f) : 0.0f);
	}
}

void ACataclysmShardRain::ShowTheLoose(double Now, float DeltaSeconds)
{
	TArray<FVector> CameDown;
	for (auto It = Loose.CreateIterator(); It; ++It)
	{
		const float Share = static_cast<float>(Now - It->From) / (It->bWhole ? WholeFallsSeconds : FallsSeconds);
		constexpr double BreaksOverTheFloorCm = 14.0;
		const bool bCameDown = It->bWhole && It->At.Z < It->FloorCm + BreaksOverTheFloorCm;
		if (bCameDown)
		{
			CameDown.Add(It->At);
		}
		if (Share >= 1.0f || bCameDown)
		{
			It.RemoveCurrentSwap();
			continue;
		}
		It->Speed.Z -= 980.0 * DeltaSeconds;
		It->At += It->Speed * DeltaSeconds;
		It->Lay = FQuat(It->About, (It->bWhole ? 3.0f : 9.0f) * DeltaSeconds) * It->Lay;
		// IT IS GONE IN FINE DOTS before it could be seen to sink into the floor.
		Write(It->At, It->Speed * DeltaSeconds, It->Lay, It->Long, It->Wide, It->Number, 0.0f, 0.0f, FMath::Clamp((Share - 0.5f) / 0.5f, 0.0f, 1.0f));
	}
	for (const FVector& At : CameDown)
	{
		Break(At, FVector::UpVector, 4);
	}
}

void ACataclysmShardRain::ShowTheFlashes(double Now)
{
	using namespace CataclysmShardRainLookFile;
	if (Flashes.Num() > FCataclysmShardRainLook::MostFlashes)
	{
		Flashes.RemoveAt(0, Flashes.Num() - FCataclysmShardRainLook::MostFlashes);
	}
	const FVector Camera = UpToTheCamera(*GetWorld());
	for (auto It = Flashes.CreateIterator(); It; ++It)
	{
		const float Share = static_cast<float>(Now - It->From) / FlashSeconds;
		if (Share >= 1.0f)
		{
			It.RemoveCurrent();
			continue;
		}
		// BEFORE THE BODY, not half in it.
		constexpr double BeforeTheBodyCm = 22.0;
		Write(It->At + Camera * BeforeTheBodyCm, FVector::ZeroVector, Along(Camera, It->Rolled), 1.0f, DrawnWide, /*Number=*/-1, 0.0f, 1.0f - Share);
	}
}

void ACataclysmShardRain::Draw()
{
	const int32 Shown = Places.Num();
	if (Shown == 0)
	{
		if (Glass->GetInstanceCount() > 0)
		{
			Glass->ClearInstances();
		}
		return;
	}
	// THOSE THAT ARE LEFT OVER from the frame before lie in the first, as large as nothing: to take one away builds all anew.
	for (int32 Index = Shown; Index < Glass->GetInstanceCount(); ++Index)
	{
		const FTransform First = Places[0];
		Places.Add(First);
		PlacesBefore.Add(First);
		Numbers.Append({0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f});
	}
	for (int32 Index = Glass->GetInstanceCount(); Index < Places.Num(); ++Index)
	{
		Glass->AddInstance(Places[Index], /*bWorldSpace=*/true);
	}
	Glass->BatchUpdateInstancesTransforms(0, Places, PlacesBefore, /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/false, /*bTeleport=*/false);
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		Glass->SetCustomData(Index, MakeArrayView(Numbers.GetData() + Index * NumbersEach, NumbersEach), /*bMarkRenderStateDirty=*/false);
	}
	Glass->MarkRenderInstancesDirty();
}

void ACataclysmShardRain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const AActor* Whose = User.Get();
	Uses = Whose && !UCataclysmSkillEffects::IsDead(Whose) ? Uses : 0;
	Places.Reset();
	PlacesBefore.Reset();
	Numbers.Reset();
	ShowTheWaiting(Now);
	ShowTheGathered(Now, DeltaSeconds);
	ShowTheFlying(Now);
	ShowTheStuck(Now);
	ShowTheLoose(Now, DeltaSeconds);
	ShowTheFlashes(Now);
	Draw();
	if (Uses == 0 && Gathered.IsEmpty() && Flying.IsEmpty() && Stuck.IsEmpty() && Loose.IsEmpty() && Flashes.IsEmpty())
	{
		Destroy();
	}
}
